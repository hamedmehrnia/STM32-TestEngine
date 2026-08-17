#ifndef CAPTURE_H
#define CAPTURE_H

#include <stdint.h>
#include <stdbool.h>

#define MAX_LINE_LEN   64
#define MAX_LINES      100

void Capture_Init(void);

void Capture_ByteReceived(uint8_t byte);

bool Capture_IsLineReady(void);

void Capture_GetLine(char *out_buf, uint16_t max_len);



bool Capture_IsScriptComplete(void);

uint16_t Capture_GetLineCount(void);

bool Capture_GetScriptLine(uint16_t index, char *out_buf, uint16_t max_len);

void Capture_ResetScript(void);

#endif
