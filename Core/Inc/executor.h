#ifndef EXECUTOR_H
#define EXECUTOR_H

#include "parser.h"
#include <stdint.h>
#include <stdbool.h>

// what happened when we ran one command
typedef struct {
    bool     passed;
    uint32_t actual_value;    // raw result for SPI / I2C / GPIO
    float    actual_voltage;  // result for ADC, in volts
    bool     is_voltage;      // true means read actual_voltage, not actual_value
    char     message[48];
} ExecutorResult;

void Executor_Init(void);

// actually talks to the real hardware for one command
void Executor_RunCommand(const ParsedCommand *cmd, ExecutorResult *result);

#endif
