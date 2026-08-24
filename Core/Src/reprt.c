#include "report.h"
#include <string.h>

static ReportEntry entries[MAX_REPORT_ENTRIES];
static uint16_t entry_count = 0;

// clears out any old results, called before a new script starts running
void Report_Init(void)
{
    entry_count = 0;
    memset(entries, 0, sizeof(entries));
}

// adds one finished test result to the list
void Report_AddResult(const char *name, bool passed, const char *value_str)
{
    if (entry_count >= MAX_REPORT_ENTRIES) {
        return;
    }
    ReportEntry *e = &entries[entry_count];
    strncpy(e->name, name, REPORT_NAME_LEN - 1);
    e->name[REPORT_NAME_LEN - 1] = '\0';
    e->passed = passed;
    strncpy(e->value_str, value_str, REPORT_VALUE_LEN - 1);
    e->value_str[REPORT_VALUE_LEN - 1] = '\0';
    entry_count++;
}

uint16_t Report_GetCount(void)
{
    return entry_count;
}

const ReportEntry* Report_Get(uint16_t index)
{
    if (index >= entry_count) return NULL;
    return &entries[index];
}

uint16_t Report_GetPassedCount(void)
{
    uint16_t count = 0;
    for (uint16_t i = 0; i < entry_count; i++) {
        if (entries[i].passed) count++;
    }
    return count;
}
