#include "button_driver.h"

/* Active LOW: pressing the button connects the pin to GND (0) */
#ifndef BUTTON_ACTIVE_LEVEL
#define BUTTON_ACTIVE_LEVEL 0
#endif

static bool    stable_state   = false;
static uint8_t debounce_count = 0u;

void button_init(uint pin)
{
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_IN);
    gpio_pull_up(pin);
    busy_wait_us(10); /* Allow internal ~60k pull-up RC to settle before initial read */

    stable_state   = button_is_pressed(pin);
    debounce_count = 0u;
}

bool button_is_pressed(uint pin)
{
    return gpio_get(pin) == BUTTON_ACTIVE_LEVEL;
}

button_event_t button_sample(uint pin)
{
    bool raw = button_is_pressed(pin);

    if (raw == stable_state) {
        debounce_count = 0u;
        return BUTTON_EVENT_NONE;
    }

    debounce_count++;
    if (debounce_count >= BUTTON_DEBOUNCE_COUNT) {
        stable_state   = raw;
        debounce_count = 0u;
        return stable_state ? BUTTON_EVENT_PRESSED : BUTTON_EVENT_RELEASED;
    }

    return BUTTON_EVENT_NONE;
}

bool button_get_stable(void)
{
    return stable_state;
}
