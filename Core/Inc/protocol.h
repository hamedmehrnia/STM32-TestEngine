#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdint.h>
#include <stdbool.h>

// sends one line of text out over UART, this is the only place that touches the wire
void Protocol_Send(const char *msg);

void Protocol_SendHello(void);
void Protocol_SendAck(void);
void Protocol_SendNack(const char *reason);
void Protocol_SendState(const char *state_name);
void Protocol_SendParseErr(uint16_t line, const char *msg);
void Protocol_SendParseOk(uint16_t tests, uint16_t commands);
void Protocol_SendParseFail(uint16_t errors);
void Protocol_SendCmdResult(const char *test_name, uint16_t line, uint16_t attempt,
                             bool passed, const char *value_str, const char *msg);
void Protocol_SendTestDone(const char *test_name, bool passed);
void Protocol_SendScriptDone(uint16_t passed, uint16_t total, bool aborted);

#endif
