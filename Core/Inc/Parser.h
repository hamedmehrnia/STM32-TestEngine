#ifndef INC_PARSER_H_
#define INC_PARSER_H_



#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

#define MAX_LINE_LEN     64
#define MAX_COMMANDS     100
#define MAX_ERRORS       100


typedef enum {
    CMD_DELAY,
    CMD_SPI_WRITE,
    CMD_SPI_READ,
    CMD_I2C_WRITE,
    CMD_I2C_READ,
    CMD_ADC_READ,
    CMD_GPIO_READ,
    CMD_UNKNOWN    // Last will always be fore unknown
} CommandType;



typedef struct {
    CommandType type;
    uint16_t    source_line;  // Line number in source File

    uint32_t    arg1;		// getting args
    uint32_t    value;        // sending values
    uint32_t    read_len;

    bool        has_expect;
    uint32_t    expect;

    bool        has_range;
    int32_t     min_value;
    int32_t     max_value;

} ParsedCommand;

typedef struct {
    uint16_t    line_number;
    char        message[48];
} ParseError;



void Parser_Init(void);


void Parser_ParseLine(const char *line, uint16_t line_number); // parse one line to command or error

bool Parser_HasErrors(void);  // after parsing all lines gives status

uint16_t Parser_GetErrorCount(void);
const ParseError* Parser_GetError(uint16_t index);

uint16_t Parser_GetCommandCount(void);
const ParsedCommand* Parser_GetCommand(uint16_t index);




#endif /* INC_PARSER_H_ */
