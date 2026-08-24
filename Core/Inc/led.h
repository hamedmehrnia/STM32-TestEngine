#ifndef LED_H
#define LED_H

#include <stdbool.h>

// the three visual states our device can show the user
typedef enum {
    LED_OK,       // green solid, everything is fine, nothing running
    LED_RUNNING,  // green blinking, a test script is running right now
    LED_FAIL      // red solid, something failed
} LedState;

void LED_Init(void);
void LED_SetState(LedState new_state);

// call this every loop, it handles the blinking timing without blocking anything
void LED_Update(void);

#endif
