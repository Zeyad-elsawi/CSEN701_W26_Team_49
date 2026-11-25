#include "limit_switch.h"

/*
 * Because COM is wired to GND and internal pull-up is enabled on NO:
 * - Not pressed = HIGH (1)
 * - Pressed     = LOW  (0)
 */
#ifndef LIMIT_SWITCH_ACTIVE_LEVEL
#define LIMIT_SWITCH_ACTIVE_LEVEL 0
#endif

static bool    stable_state   = false;
static uint8_t debounce_count = 0u;

void limit_switch_init(uint pin)
{
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_IN);
    gpio_pull_up(pin);
    busy_wait_us(10); /* Allow internal ~60k pull-up RC to settle before initial read */

    stable_state   = limit_switch_is_triggered(pin);
    debounce_count = 0u;
}

bool limit_switch_is_triggered(uint pin)
{
    return gpio_get(pin) == LIMIT_SWITCH_ACTIVE_LEVEL;
}

limit_switch_event_t limit_switch_sample(uint pin)
{
    bool raw = limit_switch_is_triggered(pin);

    if (raw == stable_state) {
        debounce_count = 0u;
        return LIMIT_SWITCH_EVENT_NONE;
    }

    debounce_count++;
    if (debounce_count >= LIMIT_SWITCH_DEBOUNCE_COUNT) {
        stable_state   = raw;
        debounce_count = 0u;
        return stable_state ? LIMIT_SWITCH_EVENT_TRIGGERED : LIMIT_SWITCH_EVENT_RELEASED;
    }

    return LIMIT_SWITCH_EVENT_NONE;
}

bool limit_switch_get_stable(void)
{
    return stable_state;
}
