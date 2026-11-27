#include "button_driver.h"

/* Active LOW: pressing the button connects the pin to GND (0) */
#define BUTTON_ACTIVE_LEVEL 0

void button_init(uint pin)
{
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_IN);
    gpio_pull_up(pin);
}

bool button_is_pressed(uint pin)
{
    return gpio_get(pin) == BUTTON_ACTIVE_LEVEL;
}

