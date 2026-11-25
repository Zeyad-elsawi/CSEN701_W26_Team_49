#include "electromagnet_driver.h"

#if ELECTROMAGNET_RELAY_ACTIVE_LOW
#define RELAY_ON_LEVEL  false
#define RELAY_OFF_LEVEL true
#else
#define RELAY_ON_LEVEL  true
#define RELAY_OFF_LEVEL false
#endif

static bool is_holding_state = false;

void electromagnet_init_state(uint pin, bool start_holding)
{
    gpio_init(pin);
    /* Write the desired logic level BEFORE enabling output to prevent a boot click */
    gpio_put(pin, start_holding ? RELAY_ON_LEVEL : RELAY_OFF_LEVEL);
    gpio_set_dir(pin, GPIO_OUT);
    is_holding_state = start_holding;
}

void electromagnet_init(uint pin)
{
    electromagnet_init_state(pin, false);
}

void electromagnet_hold(uint pin)
{
    gpio_put(pin, RELAY_ON_LEVEL);
    is_holding_state = true;
}

void electromagnet_release(uint pin)
{
    gpio_put(pin, RELAY_OFF_LEVEL);
    is_holding_state = false;
}

bool electromagnet_is_holding(uint pin)
{
    (void)pin; /* state is tracked internally; pin kept for a uniform API */
    return is_holding_state;
}
