#include "parser.h"
#include <string.h>
#include <stdlib.h>

static ParsedCommand command_list[MAX_COMMANDS];
static uint16_t command_count = 0;

static ParseError error_list[MAX_ERRORS];
static uint16_t error_count = 0;


typedef struct { // Init commends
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


static CommandType lookup_command(const char *name)
{
    for (uint8_t i = 0; i < COMMAND_TABLE_SIZE; i++) {
        if (strcmp(name, command_table[i].name) == 0) {
            return command_table[i].type;
        }
    }
    return CMD_UNKNOWN;
}

static void add_error(uint16_t line_number, const char *msg)
{
    if (error_count < MAX_ERRORS) {
        error_list[error_count].line_number = line_number;
        strncpy(error_list[error_count].message, msg, sizeof(error_list[error_count].message) - 1);
        error_list[error_count].message[sizeof(error_list[error_count].message) - 1] = '\0';
        error_count++;
    }
}


static bool parse_delay(char *args, ParsedCommand *out, uint16_t line_number)
{

	char *token = strtok(args, " ");
    if (token == NULL) {
        add_error(line_number, "DELAY needs 1 argument (ms)");
        return false;
    }

    char *endptr;
    long val = strtol(token, &endptr, 10);
    if (*endptr != '\0' || val < 0) {
        add_error(line_number, "DELAY argument must be a positive number");
        return false;
    }

    out->type = CMD_DELAY;
    out->value = (uint32_t)val;
    out->source_line = line_number;
    return true;
}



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

    CommandType type = lookup_command(cmd_name);

    if (type == CMD_UNKNOWN) {
        char msg[48];
        snprintf(msg, sizeof(msg), "Unknown command: %.20s", cmd_name);
        add_error(line_number, msg);
        return;
    }

    char *rest = strtok(NULL, "");

    if (command_count >= MAX_COMMANDS) {
        add_error(line_number, "Too many commands (buffer full)");
        return;
    }

    ParsedCommand *out = &command_list[command_count];
    bool success = false;

    switch (type) {
        case CMD_DELAY:
            success = parse_delay(rest, out, line_number);
            break;

        case CMD_SPI_WRITE:
        case CMD_SPI_READ:
        case CMD_I2C_WRITE:
        case CMD_I2C_READ:
        case CMD_ADC_READ:
        case CMD_GPIO_READ:
            add_error(line_number, "Command not implemented yet");
            success = false;
            break;

        default:
            success = false;
            break;
    }

    if (success) {
        command_count++;
    }
}


void Parser_Init(void)
{
    command_count = 0;
    error_count = 0;
    memset(command_list, 0, sizeof(command_list));
    memset(error_list, 0, sizeof(error_list));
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
