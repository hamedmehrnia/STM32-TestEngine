#ifndef PARSER_H
#define PARSER_H

#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>

#define MAX_LINE_LEN     64
#define MAX_COMMANDS     100
#define MAX_TESTS        32
#define MAX_ERRORS       100
#define MAX_TEST_NAME_LEN  24
#define MAX_RETRY        10   // how many times a single command may retry, top limit
#define MAX_REPEAT       10   // how many times a whole test block may repeat, top limit

// this lists every command word our script language understands
typedef enum {
    CMD_DELAY,
    CMD_SPI_WRITE,
    CMD_SPI_READ,
    CMD_I2C_WRITE,
    CMD_I2C_READ,
    CMD_ADC_READ,
    CMD_GPIO_READ,
    CMD_UNKNOWN
} CommandType;

// one parsed command, ready to be executed later, no text parsing needed anymore
typedef struct {
    CommandType type;
    uint16_t    source_line;

    uint32_t    arg1;
    uint32_t    value;
    uint32_t    read_len;

    bool        has_expect;
    uint32_t    expect;

    bool        has_range;
    float       min_voltage;
    float       max_voltage;

    uint32_t    retry_count;   // 0 means try once, no retry
} ParsedCommand;

// one TEST ... ENDTEST block, and which commands belong to it
typedef struct {
    char        name[MAX_TEST_NAME_LEN];
    uint16_t    first_command_index;
    uint16_t    command_count;
    uint16_t    source_line;
    uint32_t    repeat_count;   // 0 or 1 means run once, no repeat
} TestBlock;

// one parsing mistake, with the line number it happened on
typedef struct {
    uint16_t    line_number;
    char        message[48];
} ParseError;

void Parser_Init(void);

// parse one line of script text, add it to the internal lists
void Parser_ParseLine(const char *line, uint16_t line_number);

bool Parser_HasErrors(void);
uint16_t Parser_GetErrorCount(void);
const ParseError* Parser_GetError(uint16_t index);

uint16_t Parser_GetCommandCount(void);
const ParsedCommand* Parser_GetCommand(uint16_t index);

uint16_t Parser_GetTestCount(void);
const TestBlock* Parser_GetTest(uint16_t index);

#endif
