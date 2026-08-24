#include "capture.h"
#include <string.h>

static char rx_buffer[MAX_LINE_LEN];
static uint16_t rx_index = 0;
static volatile bool line_ready = false;
static char completed_line[MAX_LINE_LEN];

// resets everything back to empty, used at boot
void Capture_Init(void)
{
    rx_index = 0;
    line_ready = false;
    memset(rx_buffer, 0, sizeof(rx_buffer));
    memset(completed_line, 0, sizeof(completed_line));
}

// this runs inside an interrupt so it must stay fast and simple
void Capture_ByteReceived(uint8_t byte)
{
    if (line_ready) {
        return; // previous line not read yet, drop new bytes for now
    }

    if (byte == '\r') {
        return; // ignore carriage return, we only care about the real end marker
    }

    if (byte == '\n') {
        if (rx_index == 0) {
            return; // empty line, nothing to do
        }
        rx_buffer[rx_index] = '\0';
        strcpy(completed_line, rx_buffer);
        rx_index = 0;
        line_ready = true;
        return;
    }

    if (rx_index < (MAX_LINE_LEN - 1)) {
        rx_buffer[rx_index++] = (char)byte;
    }
}

// just checks the flag, does not change anything
bool Capture_IsLineReady(void)
{
    return line_ready;
}

// copies the finished line out and clears the flag so a new line can come in
void Capture_GetLine(char *out_buf, uint16_t max_len)
{
    strncpy(out_buf, completed_line, max_len - 1);
    out_buf[max_len - 1] = '\0';
    line_ready = false;
}
