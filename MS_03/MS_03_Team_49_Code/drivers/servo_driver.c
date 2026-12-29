#include "servo_driver.h"
#include "hardware/pwm.h"
#include "hardware/clocks.h"

#ifdef USE_FREERTOS
#include <FreeRTOS.h>
#include <task.h>
#endif

#define SERVO_PWM_TOP      19999u  /* 20,000 ticks @ 1 MHz = 20 ms period (50 Hz) */
/*
 * SG90 datasheet range: ~0.5 ms = 0 deg, ~2.4 ms = 180 deg.
 * (The generic 1.0..2.0 ms range only gives ~90 deg of travel on an SG90.)
 * If the horn buzzes/strains at the ends, nudge these inward (e.g. 600 / 2300).
 */
#define SERVO_MIN_PULSE_US 500u    /* 0 degrees   (~0.5 ms) */
#define SERVO_MAX_PULSE_US 2400u   /* 180 degrees (~2.4 ms) */
#define SERVO_CLKDIV_MIN   1.0f
#define SERVO_CLKDIV_MAX   255.9375f
#ifndef SERVO_INVERT
#define SERVO_INVERT       0u      /* 0 = 500->1450 us rotates ACW (left) */
#endif

static uint8_t current_angle_deg = 0u;

static uint16_t angle_to_pulse_us(uint8_t angle_deg)
{
    if (angle_deg > 180u) {
        angle_deg = 180u;
    }
#if SERVO_INVERT
    uint8_t eff = (uint8_t)(180u - angle_deg);
#else
    uint8_t eff = angle_deg;
#endif
    return (uint16_t)(SERVO_MIN_PULSE_US +
        ((uint32_t)eff * (SERVO_MAX_PULSE_US - SERVO_MIN_PULSE_US)) / 180u);
}

void servo_init(uint pin)
{
    gpio_set_function(pin, GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(pin);

    /* Calculate clock divider so the PWM counter ticks at exactly 1 MHz (1 us per tick) */
    uint32_t sys_hz = clock_get_hz(clk_sys);
    float div = (float)sys_hz / 1000000.0f;
    if (div < SERVO_CLKDIV_MIN) {
        div = SERVO_CLKDIV_MIN;
    } else if (div > SERVO_CLKDIV_MAX) {
        div = SERVO_CLKDIV_MAX;
    }

    pwm_set_enabled(slice, false);
    pwm_set_wrap(slice, SERVO_PWM_TOP);
    pwm_set_clkdiv(slice, div);
    pwm_set_gpio_level(pin, angle_to_pulse_us(0u));
    pwm_set_enabled(slice, true);

    current_angle_deg = 0u;
}

void servo_set_angle(uint pin, uint8_t angle_deg)
{
    if (angle_deg > 180u) {
        angle_deg = 180u;
    }

    pwm_set_gpio_level(pin, angle_to_pulse_us(angle_deg));
    current_angle_deg = angle_deg;
}

uint8_t servo_get_angle(void)
{
    return current_angle_deg;
}

void servo_release_reward(uint pin)
{
    servo_set_angle(pin, 90u);
#ifdef USE_FREERTOS
    if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) {
        vTaskDelay(pdMS_TO_TICKS(2000u));
    } else {
        sleep_ms(2000u);
    }
#else
    sleep_ms(2000u);
#endif
    servo_set_angle(pin, 0u);
}
