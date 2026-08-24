#ifndef REPORT_H
#define REPORT_H

#include <stdint.h>
#include <stdbool.h>

#define MAX_REPORT_ENTRIES   32
#define REPORT_NAME_LEN      24
#define REPORT_VALUE_LEN     20

// one finished test result, kept in memory for later (like a CSV export)
typedef struct {
    char name[REPORT_NAME_LEN];
    bool passed;
    char value_str[REPORT_VALUE_LEN];
} ReportEntry;

void Report_Init(void);
void Report_AddResult(const char *name, bool passed, const char *value_str);

uint16_t Report_GetCount(void);
const ReportEntry* Report_Get(uint16_t index);
uint16_t Report_GetPassedCount(void);

#endif
