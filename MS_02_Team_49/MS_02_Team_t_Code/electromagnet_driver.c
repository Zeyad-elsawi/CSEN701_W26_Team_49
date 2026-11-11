#include "electromagnet_driver.h"

/*
 * Standard 1-channel relay modules are Active-HIGH (or Active-LOW if optocoupler).
 * Set RELAY_ON_LEVEL to 1 if HIGH closes the relay, or 0 if LOW closes the relay.
 */
#define RELAY_ON_LEVEL 1

static bool is_holding_state = false;

void electromagnet_init(uint pin)
{
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_OUT);
    electromagnet_release(pin);
}

void electromagnet_hold(uint pin)
{
    gpio_put(pin, RELAY_ON_LEVEL);
    is_holding_state = true;
}

void electromagnet_release(uint pin)
{
    gpio_put(pin, !RELAY_ON_LEVEL);
    is_holding_state = false;
}

bool electromagnet_is_holding(uint pin)
{
    (void)pin; /* state is tracked internally; pin kept for a uniform API */
    return is_holding_state;
}

