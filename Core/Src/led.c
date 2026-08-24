#include "led.h"
#include "main.h"

#define BLINK_INTERVAL_MS   300

static LedState current_state = LED_OK;
static uint32_t last_toggle_tick = 0;
static bool green_on = true;

// turns both LEDs off, then sets the one we actually need
static void apply_leds(bool green, bool red)
{
    HAL_GPIO_WritePin(LEDGREEN_GPIO_Port, LEDGREEN_Pin, green ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LEDRED_GPIO_Port, LEDRED_Pin, red ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void LED_Init(void)
{
    current_state = LED_OK;
    apply_leds(true, false);
}

// changes what the LEDs should show, takes effect right away
void LED_SetState(LedState new_state)
{
    current_state = new_state;
    last_toggle_tick = HAL_GetTick();
    green_on = true;

    switch (current_state) {
        case LED_OK:      apply_leds(true, false);  break;
        case LED_RUNNING: apply_leds(true, false);  break; // starts lit, will blink in LED_Update
        case LED_FAIL:    apply_leds(false, true);  break;
    }
}

// call this often (every main loop pass), it only actually does something during blinking
void LED_Update(void)
{
    if (current_state != LED_RUNNING) {
        return; // only the running state blinks, others stay steady
    }

    uint32_t now = HAL_GetTick();
    if ((now - last_toggle_tick) >= BLINK_INTERVAL_MS) {
        green_on = !green_on;
        apply_leds(green_on, false);
        last_toggle_tick = now;
    }
}
