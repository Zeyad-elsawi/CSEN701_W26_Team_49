#include "cap_touch_sensor.h"

/*
 * Standard TTP223 capacitive touch modules output HIGH (1) when touched.
 * If your module is configured as active-LOW, change this single value to 0.
 */
#ifndef CAP_TOUCH_ACTIVE_LEVEL
#define CAP_TOUCH_ACTIVE_LEVEL 1
#endif

static bool    stable_state   = false;
static uint8_t debounce_count = 0u;

void cap_touch_init(uint pin)
{
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_IN);
    gpio_pull_down(pin);
    busy_wait_us(10); /* Allow internal pull-down RC to settle before initial read */

    stable_state   = cap_touch_is_active(pin);
    debounce_count = 0u;
}

bool cap_touch_is_active(uint pin)
{
    return gpio_get(pin) == CAP_TOUCH_ACTIVE_LEVEL;
}

cap_touch_event_t cap_touch_sample(uint pin)
{
    bool raw = cap_touch_is_active(pin);

    if (raw == stable_state) {
        debounce_count = 0u;
        return CAP_TOUCH_EVENT_NONE;
    }

    debounce_count++;
    if (debounce_count >= CAP_TOUCH_DEBOUNCE_COUNT) {
        stable_state   = raw;
        debounce_count = 0u;
        return stable_state ? CAP_TOUCH_EVENT_ACTIVATED : CAP_TOUCH_EVENT_RELEASED;
    }

    return CAP_TOUCH_EVENT_NONE;
}

bool cap_touch_get_stable(void)
{
    return stable_state;
}
