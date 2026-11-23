#include "buzzer_driver.h"
#include "hardware/pwm.h"
#include "hardware/clocks.h"

/*
 * This is a 2-leg PASSIVE piezo buzzer: it only makes sound while its signal
 * pin is driven with an oscillating square wave (a tone), unlike a 3-pin
 * active buzzer module which beeps on a steady HIGH. So instead of
 * gpio_put(), we drive GP6 with PWM at an audible frequency and use the
 * duty cycle (0% = silent, 50% = tone) as the on/off switch.
 */
#define BUZZER_TONE_HZ   2000u   /* ~2 kHz tone, clearly audible on a small piezo disc */
#define BUZZER_PWM_TOP   999u    /* 1000 PWM steps per cycle */

static bool buzzer_is_on = false;

void buzzer_init(uint pin)
{
    gpio_set_function(pin, GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(pin);

    float div = (float)clock_get_hz(clk_sys) / (BUZZER_TONE_HZ * (float)(BUZZER_PWM_TOP + 1u));

    pwm_set_wrap(slice, BUZZER_PWM_TOP);
    pwm_set_clkdiv(slice, div);
    pwm_set_gpio_level(pin, 0);
    pwm_set_enabled(slice, true);

    buzzer_is_on = false;
}

void buzzer_on(uint pin)
{
    /* 50% duty cycle square wave = audible tone */
    pwm_set_gpio_level(pin, (BUZZER_PWM_TOP + 1u) / 2u);
    buzzer_is_on = true;
}

void buzzer_off(uint pin)
{
    pwm_set_gpio_level(pin, 0);
    buzzer_is_on = false;
}

void buzzer_toggle(uint pin)
{
    if (buzzer_is_on) {
        buzzer_off(pin);
    } else {
        buzzer_on(pin);
    }
}

void buzzer_beep_ms(uint pin, uint32_t duration_ms)
{
    buzzer_on(pin);
    sleep_ms(duration_ms);
    buzzer_off(pin);
}
