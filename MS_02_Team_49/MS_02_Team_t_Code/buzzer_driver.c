#include "buzzer_driver.h"

/*
 * Most 2-pin buzzers and 3-pin buzzer modules are Active-HIGH (1 = sound ON).
 * If your 3-pin buzzer module beeps when LOW, change BUZZER_ACTIVE_LEVEL to 0.
 */
#define BUZZER_ACTIVE_LEVEL 1

void buzzer_init(uint pin)
{
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_OUT);
    buzzer_off(pin);
}

void buzzer_on(uint pin)
{
    gpio_put(pin, BUZZER_ACTIVE_LEVEL);
}

void buzzer_off(uint pin)
{
    gpio_put(pin, !BUZZER_ACTIVE_LEVEL);
}

void buzzer_toggle(uint pin)
{
    gpio_xor_mask(1u << pin);
}

void buzzer_beep_ms(uint pin, uint32_t duration_ms)
{
    buzzer_on(pin);
    sleep_ms(duration_ms);
    buzzer_off(pin);
}

