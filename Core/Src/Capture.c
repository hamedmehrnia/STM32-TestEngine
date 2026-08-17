#include "capture.h"
#include <string.h>

static char rx_buffer[MAX_LINE_LEN];
static uint16_t rx_index = 0;

static volatile bool line_ready = false; // check for \n then it will be true

static char completed_line[MAX_LINE_LEN]; // last line received will save here

static char script_lines[MAX_LINES][MAX_LINE_LEN]; // Scripts save here
static uint16_t script_line_count = 0;
static volatile bool script_complete = false;

void Capture_Init(void)
{
    rx_index = 0;
    line_ready = false;
    memset(rx_buffer, 0, sizeof(rx_buffer));
    memset(completed_line, 0, sizeof(completed_line));
    Capture_ResetScript();
}

void Capture_ByteReceived(uint8_t byte)
{
    if (line_ready) {
        return;
    }

    if (byte == '\r' || byte == '\n') {
        if (rx_index == 0) {
            return;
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

bool Capture_IsLineReady(void)
{
    return line_ready;
}

void Capture_GetLine(char *out_buf, uint16_t max_len)
{
    strncpy(out_buf, completed_line, max_len - 1);
    out_buf[max_len - 1] = '\0';
    line_ready = false;
}

bool Capture_IsScriptComplete(void)
{
    return script_complete;
}

uint16_t Capture_GetLineCount(void)
{
    return script_line_count;
}

bool Capture_GetScriptLine(uint16_t index, char *out_buf, uint16_t max_len)
{
    if (index >= script_line_count) {
        return false;
    }
    strncpy(out_buf, script_lines[index], max_len - 1);
    out_buf[max_len - 1] = '\0';
    return true;
}

void Capture_ResetScript(void)
{
    script_line_count = 0;
    script_complete = false;
    memset(script_lines, 0, sizeof(script_lines));
}

