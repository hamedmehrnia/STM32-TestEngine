#include "protocol.h"
#include "main.h"
#include <string.h>
#include <stdio.h>

#define FW_VERSION     "1.0.0"
#define PROTO_VERSION  "1"

// the only function that actually writes bytes to the UART wire
void Protocol_Send(const char *msg)
{
    HAL_UART_Transmit(&huart1, (uint8_t*)msg, strlen(msg), 100);
}

// tells the PC our firmware version, sent at boot and also on request
void Protocol_SendHello(void)
{
    char msg[64];
    snprintf(msg, sizeof(msg), "HELLO|fw=%s|proto=%s\r\n", FW_VERSION, PROTO_VERSION);
    Protocol_Send(msg);
}

// confirms one line was received correctly, this is what unblocks the PC to send the next line
void Protocol_SendAck(void)
{
    Protocol_Send("ACK\r\n");
}

// tells the PC something was rejected, and why
void Protocol_SendNack(const char *reason)
{
    char msg[80];
    snprintf(msg, sizeof(msg), "NACK|reason=%s\r\n", reason);
    Protocol_Send(msg);
}

// tells the PC our current state changed, so its UI can update
void Protocol_SendState(const char *state_name)
{
    char msg[40];
    snprintf(msg, sizeof(msg), "STATE|value=%s\r\n", state_name);
    Protocol_Send(msg);
}

// reports one mistake found while reading the script
void Protocol_SendParseErr(uint16_t line, const char *msg_text)
{
    char msg[96];
    snprintf(msg, sizeof(msg), "PARSE_ERR|line=%u|msg=%s\r\n", line, msg_text);
    Protocol_Send(msg);
}

// tells the PC the whole script was read with no mistakes
void Protocol_SendParseOk(uint16_t tests, uint16_t commands)
{
    char msg[64];
    snprintf(msg, sizeof(msg), "PARSE_OK|tests=%u|commands=%u\r\n", tests, commands);
    Protocol_Send(msg);
}

// tells the PC the script had mistakes and cannot run
void Protocol_SendParseFail(uint16_t errors)
{
    char msg[48];
    snprintf(msg, sizeof(msg), "PARSE_FAIL|errors=%u\r\n", errors);
    Protocol_Send(msg);
}

// reports the outcome of one single command, right after it ran
void Protocol_SendCmdResult(const char *test_name, uint16_t line, uint16_t attempt,
                             bool passed, const char *value_str, const char *msg_text)
{
    char msg[128];
    if (passed) {
        snprintf(msg, sizeof(msg), "CMD_RESULT|test=%s|line=%u|attempt=%u|status=OK|value=%s\r\n",
                 test_name, line, attempt, value_str);
    } else {
        snprintf(msg, sizeof(msg), "CMD_RESULT|test=%s|line=%u|attempt=%u|status=FAIL|value=%s|msg=%s\r\n",
                 test_name, line, attempt, value_str, msg_text);
    }
    Protocol_Send(msg);
}

// reports that one whole TEST block finished, and whether it passed overall
void Protocol_SendTestDone(const char *test_name, bool passed)
{
    char msg[64];
    snprintf(msg, sizeof(msg), "TEST_DONE|name=%s|status=%s\r\n",
             test_name, passed ? "PASS" : "FAIL");
    Protocol_Send(msg);
}

// reports that the entire script finished running
void Protocol_SendScriptDone(uint16_t passed, uint16_t total, bool aborted)
{
    char msg[64];
    snprintf(msg, sizeof(msg), "SCRIPT_DONE|passed=%u|total=%u|aborted=%d\r\n",
             passed, total, aborted ? 1 : 0);
    Protocol_Send(msg);
}
