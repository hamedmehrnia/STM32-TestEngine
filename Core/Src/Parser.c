#include "parser.h"
#include <string.h>
#include <stdlib.h>

static ParsedCommand command_list[MAX_COMMANDS];
static uint16_t command_count = 0;

static ParseError error_list[MAX_ERRORS];
static uint16_t error_count = 0;

static TestBlock test_list[MAX_TESTS];
static uint16_t test_count = 0;

static bool in_test = false;
static uint16_t current_test_index = 0;

typedef struct {
    const char *name;
    CommandType type;
} CommandDef;

static const CommandDef command_table[] = {
    {"DELAY",     CMD_DELAY},
    {"SPI_WRITE", CMD_SPI_WRITE},
    {"SPI_READ",  CMD_SPI_READ},
    {"I2C_WRITE", CMD_I2C_WRITE},
    {"I2C_READ",  CMD_I2C_READ},
    {"ADC_READ",  CMD_ADC_READ},
    {"GPIO_READ", CMD_GPIO_READ},
};
#define COMMAND_TABLE_SIZE (sizeof(command_table) / sizeof(command_table[0]))

// looks up a word like "SPI_WRITE" and returns which command it means
static CommandType lookup_command(const char *name)
{
    for (uint8_t i = 0; i < COMMAND_TABLE_SIZE; i++) {
        if (strcmp(name, command_table[i].name) == 0) {
            return command_table[i].type;
        }
    }
    return CMD_UNKNOWN;
}

// stores one mistake so we can report it later
static void add_error(uint16_t line_number, const char *msg)
{
    if (error_count < MAX_ERRORS) {
        error_list[error_count].line_number = line_number;
        strncpy(error_list[error_count].message, msg, sizeof(error_list[error_count].message) - 1);
        error_list[error_count].message[sizeof(error_list[error_count].message) - 1] = '\0';
        error_count++;
    }
}

// turns text like "0x9F" or "10" into a number, base 0 means auto-detect hex
static bool parse_number(const char *str, long *out)
{
    char *endptr;
    long val = strtol(str, &endptr, 0);
    if (*endptr != '\0' || endptr == str) {
        return false;
    }
    *out = val;
    return true;
}

// turns text like "2.2V" or "2.2" into a decimal number
static bool parse_voltage(const char *str, float *out)
{
    char buf[16];
    strncpy(buf, str, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    size_t len = strlen(buf);
    if (len > 0 && (buf[len - 1] == 'V' || buf[len - 1] == 'v')) {
        buf[len - 1] = '\0';
    }

    char *endptr;
    float val = strtof(buf, &endptr);
    if (*endptr != '\0' || endptr == buf) {
        return false;
    }
    *out = val;
    return true;
}

// turns "CH1" into channel number 1
static bool parse_adc_channel(const char *token, uint32_t *channel_out)
{
    if (strncmp(token, "CH", 2) != 0) {
        return false;
    }
    long val;
    if (!parse_number(token + 2, &val) || val < 0) {
        return false;
    }
    *channel_out = (uint32_t)val;
    return true;
}

// turns "PA5" into port letter A and pin number 5, packed into one number
static bool parse_gpio_pin(const char *token, uint32_t *pin_out)
{
    if (token[0] != 'P' || token[1] < 'A' || token[1] > 'H') {
        return false;
    }
    long pin;
    if (!parse_number(token + 2, &pin) || pin < 0 || pin > 15) {
        return false;
    }
    *pin_out = ((uint32_t)token[1] << 8) | (uint32_t)pin;
    return true;
}

// finds a "RETRY=N" word anywhere in the string, removes it, and gives back the number
// if not found, retry stays 0 which means "try only once"
static bool extract_retry_token(char *str, uint32_t *retry_out)
{
    *retry_out = 0;
    if (str == NULL) {
        return true;
    }

    char *found = strstr(str, "RETRY=");
    if (found == NULL) {
        return true;
    }

    char *value_start = found + 6; // length of "RETRY="
    char *endptr;
    long val = strtol(value_start, &endptr, 10);
    if (val < 0 || val > MAX_RETRY) {
        return false;
    }
    *retry_out = (uint32_t)val;

    // remove the "RETRY=N" text by sliding the rest of the string over it
    memmove(found, endptr, strlen(endptr) + 1);
    return true;
}

// --- one function per command type, each fills in a ParsedCommand ---

static bool parse_delay(char *args, ParsedCommand *out, uint16_t line_number)
{
    char *token = strtok(args, " ");
    if (token == NULL) {
        add_error(line_number, "DELAY needs 1 argument (ms)");
        return false;
    }
    long val;
    if (!parse_number(token, &val) || val < 0) {
        add_error(line_number, "DELAY argument must be a positive number");
        return false;
    }
    out->type = CMD_DELAY;
    out->value = (uint32_t)val;
    out->source_line = line_number;
    return true;
}

static bool parse_spi_write(char *args, ParsedCommand *out, uint16_t line_number)
{
    char *token = strtok(args, " ");
    if (token == NULL) {
        add_error(line_number, "SPI_WRITE needs 1 argument (value)");
        return false;
    }
    long val;
    if (!parse_number(token, &val) || val < 0) {
        add_error(line_number, "SPI_WRITE argument must be a number");
        return false;
    }
    out->type = CMD_SPI_WRITE;
    out->value = (uint32_t)val;
    out->source_line = line_number;
    return true;
}

static bool parse_spi_read(char *args, ParsedCommand *out, uint16_t line_number)
{
    char *token = strtok(args, " ");
    if (token == NULL) {
        add_error(line_number, "SPI_READ needs a length");
        return false;
    }
    long len;
    if (!parse_number(token, &len) || len <= 0) {
        add_error(line_number, "SPI_READ length must be a positive number");
        return false;
    }

    out->type = CMD_SPI_READ;
    out->read_len = (uint32_t)len;
    out->has_expect = false;
    out->source_line = line_number;

    token = strtok(NULL, " ");
    if (token != NULL) {
        if (strncmp(token, "EXPECT=", 7) != 0) {
            add_error(line_number, "SPI_READ unexpected argument");
            return false;
        }
        long exp_val;
        if (!parse_number(token + 7, &exp_val)) {
            add_error(line_number, "SPI_READ EXPECT value invalid");
            return false;
        }
        out->has_expect = true;
        out->expect = (uint32_t)exp_val;
    }
    return true;
}

static bool parse_i2c_write(char *args, ParsedCommand *out, uint16_t line_number)
{
    char *token = strtok(args, " ");
    if (token == NULL) {
        add_error(line_number, "I2C_WRITE needs address and value");
        return false;
    }
    long addr;
    if (!parse_number(token, &addr)) {
        add_error(line_number, "I2C_WRITE address invalid");
        return false;
    }

    token = strtok(NULL, " ");
    if (token == NULL) {
        add_error(line_number, "I2C_WRITE needs a value");
        return false;
    }
    long val;
    if (!parse_number(token, &val)) {
        add_error(line_number, "I2C_WRITE value invalid");
        return false;
    }

    out->type = CMD_I2C_WRITE;
    out->arg1 = (uint32_t)addr;
    out->value = (uint32_t)val;
    out->source_line = line_number;
    return true;
}

static bool parse_i2c_read(char *args, ParsedCommand *out, uint16_t line_number)
{
    char *token = strtok(args, " ");
    if (token == NULL) {
        add_error(line_number, "I2C_READ needs address and length");
        return false;
    }
    long addr;
    if (!parse_number(token, &addr)) {
        add_error(line_number, "I2C_READ address invalid");
        return false;
    }

    token = strtok(NULL, " ");
    if (token == NULL) {
        add_error(line_number, "I2C_READ needs a length");
        return false;
    }
    long len;
    if (!parse_number(token, &len) || len <= 0) {
        add_error(line_number, "I2C_READ length invalid");
        return false;
    }

    out->type = CMD_I2C_READ;
    out->arg1 = (uint32_t)addr;
    out->read_len = (uint32_t)len;
    out->has_expect = false;
    out->source_line = line_number;

    token = strtok(NULL, " ");
    if (token != NULL) {
        if (strncmp(token, "EXPECT=", 7) != 0) {
            add_error(line_number, "I2C_READ unexpected argument");
            return false;
        }
        long exp_val;
        if (!parse_number(token + 7, &exp_val)) {
            add_error(line_number, "I2C_READ EXPECT value invalid");
            return false;
        }
        out->has_expect = true;
        out->expect = (uint32_t)exp_val;
    }
    return true;
}

static bool parse_adc_read(char *args, ParsedCommand *out, uint16_t line_number)
{
    char *token = strtok(args, " ");
    if (token == NULL) {
        add_error(line_number, "ADC_READ needs a channel (e.g. CH1)");
        return false;
    }
    uint32_t channel;
    if (!parse_adc_channel(token, &channel)) {
        add_error(line_number, "ADC_READ invalid channel format (expected CHx)");
        return false;
    }

    out->type = CMD_ADC_READ;
    out->arg1 = channel;
    out->has_range = false;
    out->source_line = line_number;

    float min_v = 0, max_v = 0;
    bool got_min = false, got_max = false;

    while ((token = strtok(NULL, " ")) != NULL) {
        if (strncmp(token, "MIN=", 4) == 0) {
            if (!parse_voltage(token + 4, &min_v)) {
                add_error(line_number, "ADC_READ MIN value invalid");
                return false;
            }
            got_min = true;
        } else if (strncmp(token, "MAX=", 4) == 0) {
            if (!parse_voltage(token + 4, &max_v)) {
                add_error(line_number, "ADC_READ MAX value invalid");
                return false;
            }
            got_max = true;
        } else {
            add_error(line_number, "ADC_READ unexpected argument");
            return false;
        }
    }

    if (got_min != got_max) {
        add_error(line_number, "ADC_READ needs both MIN and MAX together");
        return false;
    }
    if (got_min && got_max) {
        out->has_range = true;
        out->min_voltage = min_v;
        out->max_voltage = max_v;
    }
    return true;
}

static bool parse_gpio_read(char *args, ParsedCommand *out, uint16_t line_number)
{
    char *token = strtok(args, " ");
    if (token == NULL) {
        add_error(line_number, "GPIO_READ needs a pin (e.g. PA5)");
        return false;
    }
    uint32_t pin_encoded;
    if (!parse_gpio_pin(token, &pin_encoded)) {
        add_error(line_number, "GPIO_READ invalid pin format (expected Pxn)");
        return false;
    }

    out->type = CMD_GPIO_READ;
    out->arg1 = pin_encoded;
    out->has_expect = false;
    out->source_line = line_number;

    token = strtok(NULL, " ");
    if (token != NULL) {
        if (strncmp(token, "EXPECT=", 7) != 0) {
            add_error(line_number, "GPIO_READ unexpected argument");
            return false;
        }
        long exp_val;
        if (!parse_number(token + 7, &exp_val)) {
            add_error(line_number, "GPIO_READ EXPECT value invalid");
            return false;
        }
        out->has_expect = true;
        out->expect = (uint32_t)exp_val;
    }
    return true;
}

void Parser_Init(void)
{
    command_count = 0;
    error_count = 0;
    test_count = 0;
    in_test = false;
    memset(command_list, 0, sizeof(command_list));
    memset(error_list, 0, sizeof(error_list));
    memset(test_list, 0, sizeof(test_list));
}

bool Parser_HasErrors(void)
{
    return error_count > 0;
}

uint16_t Parser_GetErrorCount(void)
{
    return error_count;
}

const ParseError* Parser_GetError(uint16_t index)
{
    if (index >= error_count) return NULL;
    return &error_list[index];
}

uint16_t Parser_GetCommandCount(void)
{
    return command_count;
}

const ParsedCommand* Parser_GetCommand(uint16_t index)
{
    if (index >= command_count) return NULL;
    return &command_list[index];
}

uint16_t Parser_GetTestCount(void)
{
    return test_count;
}

const TestBlock* Parser_GetTest(uint16_t index)
{
    if (index >= test_count) return NULL;
    return &test_list[index];
}

// this is the main entry point, it reads one line and decides what to do with it
void Parser_ParseLine(const char *line, uint16_t line_number)
{
    char buf[MAX_LINE_LEN];
    strncpy(buf, line, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    if (strlen(buf) == 0) {
        return;
    }

    char *cmd_name = strtok(buf, " ");
    if (cmd_name == NULL) {
        return;
    }

    // --- TEST / ENDTEST / END are special words, not real device commands ---

    if (strcmp(cmd_name, "TEST") == 0) {
        if (in_test) {
            add_error(line_number, "Nested TEST not allowed (missing ENDTEST?)");
            return;
        }
        char *name = strtok(NULL, " ");
        if (name == NULL) {
            add_error(line_number, "TEST needs a name");
            return;
        }
        if (test_count >= MAX_TESTS) {
            add_error(line_number, "Too many tests (buffer full)");
            return;
        }

        uint32_t repeat = 1;
        char *repeat_token = strtok(NULL, " ");
        if (repeat_token != NULL) {
            if (strncmp(repeat_token, "REPEAT=", 7) != 0) {
                add_error(line_number, "TEST unexpected argument");
                return;
            }
            long val;
            if (!parse_number(repeat_token + 7, &val) || val <= 0 || val > MAX_REPEAT) {
                add_error(line_number, "TEST REPEAT value invalid");
                return;
            }
            repeat = (uint32_t)val;
        }

        TestBlock *t = &test_list[test_count];
        strncpy(t->name, name, MAX_TEST_NAME_LEN - 1);
        t->name[MAX_TEST_NAME_LEN - 1] = '\0';
        t->first_command_index = command_count;
        t->command_count = 0;
        t->source_line = line_number;
        t->repeat_count = repeat;

        current_test_index = test_count;
        test_count++;
        in_test = true;
        return;
    }

    if (strcmp(cmd_name, "ENDTEST") == 0) {
        if (!in_test) {
            add_error(line_number, "ENDTEST without matching TEST");
            return;
        }
        in_test = false;
        return;
    }

    if (strcmp(cmd_name, "END") == 0) {
        if (in_test) {
            add_error(line_number, "Missing ENDTEST before END");
        }
        return;
    }

    // --- from here on, it must be a real device command ---

    CommandType type = lookup_command(cmd_name);

    if (type == CMD_UNKNOWN) {
        char msg[48];
        snprintf(msg, sizeof(msg), "Unknown command: %.20s", cmd_name);
        add_error(line_number, msg);
        return;
    }

    if (!in_test) {
        add_error(line_number, "Command outside of TEST block");
        return;
    }

    char *rest = strtok(NULL, "");

    // pull the optional RETRY=N out of the string before the specific parser sees it
    uint32_t retry_value = 0;
    if (!extract_retry_token(rest, &retry_value)) {
        add_error(line_number, "RETRY value invalid");
        return;
    }

    if (command_count >= MAX_COMMANDS) {
        add_error(line_number, "Too many commands (buffer full)");
        return;
    }

    ParsedCommand *out = &command_list[command_count];
    bool success = false;

    switch (type) {
        case CMD_DELAY:      success = parse_delay(rest, out, line_number);      break;
        case CMD_SPI_WRITE:  success = parse_spi_write(rest, out, line_number);  break;
        case CMD_SPI_READ:   success = parse_spi_read(rest, out, line_number);   break;
        case CMD_I2C_WRITE:  success = parse_i2c_write(rest, out, line_number);  break;
        case CMD_I2C_READ:   success = parse_i2c_read(rest, out, line_number);   break;
        case CMD_ADC_READ:   success = parse_adc_read(rest, out, line_number);   break;
        case CMD_GPIO_READ:  success = parse_gpio_read(rest, out, line_number);  break;
        default:
            add_error(line_number, "Command handler missing (bug)");
            success = false;
            break;
    }

    if (success) {
        out->retry_count = retry_value;
        command_count++;
        test_list[current_test_index].command_count++;
    }
}
