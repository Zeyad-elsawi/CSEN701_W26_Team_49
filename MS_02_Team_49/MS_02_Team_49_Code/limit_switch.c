#include "limit_switch.h"

/*
 * Because COM is wired to GND and internal pull-up is enabled on NO:
 * - Not pressed = HIGH (1)
 * - Pressed     = LOW  (0)
 */
#define LIMIT_SWITCH_ACTIVE_LEVEL 0

void limit_switch_init(uint pin)
{
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_IN);
    gpio_pull_up(pin);
}

bool limit_switch_is_triggered(uint pin)
{
    return gpio_get(pin) == LIMIT_SWITCH_ACTIVE_LEVEL;
}

