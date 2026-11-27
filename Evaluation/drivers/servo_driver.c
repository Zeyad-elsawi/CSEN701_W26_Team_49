#include "servo_driver.h"
#include "hardware/pwm.h"
#include "hardware/clocks.h"

#define SERVO_PWM_TOP      19999u  /* 20,000 ticks @ 1 MHz = 20 ms period (50 Hz) */
/*
 * SG90 datasheet range: ~0.5 ms = 0 deg, ~2.4 ms = 180 deg.
 * (The generic 1.0..2.0 ms range only gives ~90 deg of travel on an SG90.)
 * If the horn buzzes/strains at the ends, nudge these inward (e.g. 600 / 2300).
 */
#define SERVO_MIN_PULSE_US 500u    /* 0 degrees   (~0.5 ms) */
#define SERVO_MAX_PULSE_US 2400u   /* 180 degrees (~2.4 ms) */

void servo_init(uint pin)
{
    gpio_set_function(pin, GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(pin);

    /* Calculate clock divider so the PWM counter ticks at exactly 1 MHz (1 us per tick) */
    uint32_t sys_hz = clock_get_hz(clk_sys);
    float div = (float)sys_hz / 1000000.0f;

    pwm_set_wrap(slice, SERVO_PWM_TOP);
    pwm_set_clkdiv(slice, div);
    pwm_set_gpio_level(pin, SERVO_MIN_PULSE_US);
    pwm_set_enabled(slice, true);
}

void servo_set_angle(uint pin, uint8_t angle_deg)
{
    if (angle_deg > 180u) {
        angle_deg = 180u;
    }

    /* Map 0..180 degrees linearly to SERVO_MIN_PULSE_US..SERVO_MAX_PULSE_US (500..2400 us) */
    uint16_t pulse_us = SERVO_MIN_PULSE_US +
        ((uint32_t)angle_deg * (SERVO_MAX_PULSE_US - SERVO_MIN_PULSE_US)) / 180u;

    pwm_set_gpio_level(pin, pulse_us);
}

void servo_release_reward(uint pin)
{
    servo_set_angle(pin, 90);
    sleep_ms(2000);
    servo_set_angle(pin, 0);
}

