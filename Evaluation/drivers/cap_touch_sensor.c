#include "cap_touch_sensor.h"

/*
 * Standard TTP223 capacitive touch modules output HIGH (1) when touched.
 * If your module is configured as active-LOW, change this single value to 0.
 */
#define CAP_TOUCH_ACTIVE_LEVEL 1

void cap_touch_init(uint pin)
{
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_IN);
    gpio_pull_down(pin);
}

bool cap_touch_is_active(uint pin)
{
    return gpio_get(pin) == CAP_TOUCH_ACTIVE_LEVEL;
}

