#include "buzzer_driver.h"
#include "hardware/pwm.h"
#include "hardware/clocks.h"

#ifdef USE_FREERTOS
#include <FreeRTOS.h>
#include <task.h>
#endif

#define BUZZER_DEFAULT_TONE_HZ  2000u   /* ~2 kHz tone, clearly audible on piezo disc */
#define BUZZER_PWM_TOP          999u    /* 1000 PWM steps per cycle */
#define BUZZER_CLKDIV_MIN       1.0f
#define BUZZER_CLKDIV_MAX       255.9375f

static bool buzzer_is_on = false;

void buzzer_set_tone(uint pin, uint32_t freq_hz)
{
    if (freq_hz == 0u) {
        buzzer_off(pin);
        return;
    }

    uint slice = pwm_gpio_to_slice_num(pin);
    float div = (float)clock_get_hz(clk_sys) / ((float)freq_hz * (float)(BUZZER_PWM_TOP + 1u));
    if (div < BUZZER_CLKDIV_MIN) {
        div = BUZZER_CLKDIV_MIN;
    } else if (div > BUZZER_CLKDIV_MAX) {
        div = BUZZER_CLKDIV_MAX;
    }

    pwm_set_clkdiv(slice, div);
}

void buzzer_init(uint pin)
{
    gpio_set_function(pin, GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(pin);

    pwm_set_enabled(slice, false);
    pwm_set_wrap(slice, BUZZER_PWM_TOP);
    buzzer_set_tone(pin, BUZZER_DEFAULT_TONE_HZ);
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

bool buzzer_is_active(void)
{
    return buzzer_is_on;
}

void buzzer_beep_ms(uint pin, uint32_t duration_ms)
{
    buzzer_on(pin);
#ifdef USE_FREERTOS
    if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) {
        vTaskDelay(pdMS_TO_TICKS(duration_ms));
    } else {
        sleep_ms(duration_ms);
    }
#else
    sleep_ms(duration_ms);
#endif
    buzzer_off(pin);
}
