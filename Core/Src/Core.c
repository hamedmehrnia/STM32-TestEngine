#include "core.h"
#include "capture.h"
#include "parser.h"
#include "executor.h"
#include "report.h"
#include "protocol.h"
#include "led.h"
#include <string.h>
#include <stdio.h>

// the four situations our device can be in
typedef enum {
    CORE_STATE_IDLE,        // waiting, nothing bad happened, green solid
    CORE_STATE_RECEIVING,   // currently getting script lines from the PC
    CORE_STATE_RUNNING,     // currently executing the test script
    CORE_STATE_FAIL_LOCK    // a test failed, staying red until a new script starts
} CoreState;

static CoreState state = CORE_STATE_IDLE;
static bool script_in_progress = false;
static uint16_t current_line_number = 0;

// changes our state, updates the LED, and tells the PC about it
static void set_state(CoreState new_state)
{
    state = new_state;

    switch (state) {
        case CORE_STATE_IDLE:
            LED_SetState(LED_OK);
            Protocol_SendState("IDLE");
            break;
        case CORE_STATE_RECEIVING:
            LED_SetState(LED_OK);
            Protocol_SendState("RECEIVING");
            break;
        case CORE_STATE_RUNNING:
            LED_SetState(LED_RUNNING);
            Protocol_SendState("RUNNING");
            break;
        case CORE_STATE_FAIL_LOCK:
            LED_SetState(LED_FAIL);
            Protocol_SendState("FAIL");
            break;
    }
}

// turns one executor result into a short text like "0x55" or "1.52V"
static void format_value(const ExecutorResult *result, char *out, uint16_t out_len)
{
    if (result->is_voltage) {
        snprintf(out, out_len, "%.2fV", result->actual_voltage);
    } else {
        snprintf(out, out_len, "0x%lX", (unsigned long)result->actual_value);
    }
}

// runs every command inside one test block, one time, and returns if it passed
static bool run_one_test_iteration(const TestBlock *test, char *last_value_out,
                                    uint16_t last_value_len, bool *aborted)
{
    bool test_passed = true;

    for (uint16_t i = 0; i < test->command_count; i++) {

        // check if the PC sent something (like ABORT) while we were busy
        if (Capture_IsLineReady()) {
            char peek[MAX_LINE_LEN];
            Capture_GetLine(peek, sizeof(peek));
            if (strcmp(peek, "ABORT") == 0) {
                *aborted = true;
                Protocol_SendAck();
                return test_passed;
            } else {
                Protocol_SendNack("busy running, only ABORT accepted");
            }
        }

        const ParsedCommand *cmd = Parser_GetCommand(test->first_command_index + i);
        ExecutorResult result;

        uint16_t attempts_allowed = (cmd->retry_count == 0) ? 1 : (uint16_t)cmd->retry_count;
        uint16_t attempt = 1;
        for (; attempt <= attempts_allowed; attempt++) {
            Executor_RunCommand(cmd, &result);
            if (result.passed) break;
        }
        if (attempt > attempts_allowed) {
            attempt = attempts_allowed; // clamp for reporting, last attempt used
        }

        char value_str[24];
        format_value(&result, value_str, sizeof(value_str));
        strncpy(last_value_out, value_str, last_value_len - 1);
        last_value_out[last_value_len - 1] = '\0';

        Protocol_SendCmdResult(test->name, cmd->source_line, attempt,
                                result.passed, value_str, result.message);

        if (!result.passed) {
            test_passed = false;
            LED_SetState(LED_FAIL); // turn red right away, stays red until a new script arrives
        }
    }

    return test_passed;
}

// runs the whole parsed script from start to finish, one test block after another
static void run_script(void)
{
    set_state(CORE_STATE_RUNNING);
    Executor_Init();
    Report_Init();

    bool any_fail = false;
    bool aborted = false;
    uint16_t total_tests = Parser_GetTestCount();

    for (uint16_t t = 0; t < total_tests && !aborted; t++) {
        const TestBlock *test = Parser_GetTest(t);
        uint32_t repeat = (test->repeat_count == 0) ? 1 : test->repeat_count;

        for (uint32_t iter = 1; iter <= repeat && !aborted; iter++) {
            char last_value[24] = "N/A";
            bool iteration_passed = run_one_test_iteration(test, last_value, sizeof(last_value), &aborted);

            if (aborted) {
                break;
            }

            char name_buf[32];
            if (repeat > 1) {
                snprintf(name_buf, sizeof(name_buf), "%s#%lu", test->name, (unsigned long)iter);
            } else {
                strncpy(name_buf, test->name, sizeof(name_buf) - 1);
                name_buf[sizeof(name_buf) - 1] = '\0';
            }

            Protocol_SendTestDone(name_buf, iteration_passed);
            Report_AddResult(name_buf, iteration_passed, last_value);

            if (!iteration_passed) {
                any_fail = true;
            }
        }
    }

    Protocol_SendScriptDone(Report_GetPassedCount(), Report_GetCount(), aborted);

    if (aborted) {
        set_state(CORE_STATE_IDLE);
    } else if (any_fail) {
        set_state(CORE_STATE_FAIL_LOCK);
    } else {
        set_state(CORE_STATE_IDLE);
    }
}

// decides whether we are allowed to start running right now, and starts it
static void handle_start(void)
{
    if (state == CORE_STATE_RUNNING) {
        Protocol_SendNack("already running");
        return;
    }
    if (Parser_GetTestCount() == 0) {
        Protocol_SendNack("no script loaded");
        return;
    }
    if (Parser_HasErrors()) {
        Protocol_SendNack("script has errors, cannot start");
        return;
    }
    Protocol_SendAck();
    run_script();
}

// resets the parser for a brand new script, called on the very first line after idle/fail
static void begin_new_script(void)
{
    Parser_Init();
    Report_Init();
    current_line_number = 0;
    script_in_progress = true;
    set_state(CORE_STATE_RECEIVING);
}

void Core_Init(void)
{
    Capture_Init();
    Executor_Init();
    Report_Init();
    LED_Init();
    Protocol_SendHello();
    set_state(CORE_STATE_IDLE);
}

// the main loop calls this over and over, this is where everything gets wired together
void Core_Process(void)
{
    if (!Capture_IsLineReady()) {
        return;
    }

    char line[MAX_LINE_LEN];
    Capture_GetLine(line, sizeof(line));

    // --- session-level commands, valid at almost any time ---

    if (strcmp(line, "HELLO") == 0) {
        Protocol_SendAck();
        Protocol_SendHello();
        return;
    }

    if (strcmp(line, "START") == 0) {
        Protocol_SendAck();
        handle_start();
        return;
    }

    if (strcmp(line, "ABORT") == 0) {
        if (script_in_progress) {
            script_in_progress = false;
            Parser_Init();
        }
        if (state != CORE_STATE_RUNNING) {
            set_state(CORE_STATE_IDLE);
        }
        Protocol_SendAck();
        return;
    }

    // --- otherwise this must be part of a script (a command line, TEST, ENDTEST, or END) ---

    if (state == CORE_STATE_RUNNING) {
        Protocol_SendNack("busy running, wait or send ABORT");
        return;
    }

    if (!script_in_progress) {
        // a brand new script must always start with a TEST line; anything
        // else here is almost certainly line noise from a freshly-opened
        // connection, not a real script — reject it instead of getting
        // stuck in RECEIVING waiting for an END that will never come
        if (strncmp(line, "TEST", 4) != 0) {
            Protocol_SendNack("expected TEST to start a new script");
            return;
        }
        begin_new_script();
    }

    current_line_number++;

    if (strcmp(line, "END") == 0) {
        script_in_progress = false;

        if (Parser_HasErrors()) {
            for (uint16_t i = 0; i < Parser_GetErrorCount(); i++) {
                const ParseError *e = Parser_GetError(i);
                Protocol_SendParseErr(e->line_number, e->message);
            }
            Protocol_SendParseFail(Parser_GetErrorCount());
        } else {
            Protocol_SendParseOk(Parser_GetTestCount(), Parser_GetCommandCount());
        }

        set_state(CORE_STATE_IDLE);
        Protocol_SendAck();
        return;
    }

    uint16_t errors_before = Parser_GetErrorCount();
    Parser_ParseLine(line, current_line_number);
    uint16_t errors_after = Parser_GetErrorCount();

    // if this exact line just caused a new mistake, tell the PC right away
    for (uint16_t i = errors_before; i < errors_after; i++) {
        const ParseError *e = Parser_GetError(i);
        Protocol_SendParseErr(e->line_number, e->message);
    }

    Protocol_SendAck();
}
