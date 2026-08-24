#ifndef CAPTURE_H
#define CAPTURE_H

#include <stdint.h>
#include <stdbool.h>

#define MAX_LINE_LEN   64

// this file only catches bytes from UART and turns them into one line at a time
void Capture_Init(void);

// call this from the UART interrupt, one byte at a time
void Capture_ByteReceived(uint8_t byte);

// ask this if a full line is ready to be read
bool Capture_IsLineReady(void);

// call this to take the ready line out (this also clears the ready flag)
void Capture_GetLine(char *out_buf, uint16_t max_len);

#endif
