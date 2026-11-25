#ifndef SERVO_DRIVER_H
#define SERVO_DRIVER_H

#include <stdint.h>
#include "pico/stdlib.h"

/*
 * ============================================================================
 * MICRO SERVO MOTOR DRIVER (SG90 - Reward Box Release: 90 deg for 2s) — MS_03
 * ============================================================================
 * WIRING TO PICO W / 2 W:
 *   - Red wire (VCC)          -> Pico VBUS (5V, Physical Pin 40)
 *   - Brown/Black wire (GND)  -> Pico GND  (Any GND pin)
 *   - Orange/Yellow (Signal)  -> Pico GP17 (Physical Pin 22, PWM Slice 0B)
 *
 * PWM MATH (Tutorial 4):
 *   Hobby servos expect a 50 Hz PWM signal (20 ms period = 20,000 us).
 *   SG90 pulse range used by this driver:
 *     -   0 deg -> ~ 500 us (0.5 ms) pulse
 *     -  90 deg -> ~1450 us (1.45 ms) pulse
 *     - 180 deg -> ~2400 us (2.4 ms) pulse
 *   By setting the PWM clock to 1 MHz (1 tick = 1 us) and TOP = 19999 (20,000 us),
 *   the compare value CC equals the pulse width directly in microseconds!
 *
 * RTOS NOTE (MS_03):
 *   In FreeRTOS tasks, call servo_set_angle(SERVO_PIN, 90) and schedule the
 *   2-second return via vTaskDelay or a software timer rather than calling the
 *   blocking helper servo_release_reward().
 * ============================================================================
 */

#ifndef SERVO_PIN
#define SERVO_PIN 17  /* GP17 is PWM Slice 0, Channel B */
#endif

/* Initialize the servo PWM slice at 50 Hz and move to 0 degrees (closed) */
void servo_init(uint pin);

/* Set the servo angle between 0 and 180 degrees (non-blocking) */
void servo_set_angle(uint pin, uint8_t angle_deg);

/* Returns the last commanded servo angle (0..180 degrees) */
uint8_t servo_get_angle(void);

/* Blocking convenience helper (uses vTaskDelay under FreeRTOS; prefer servo_set_angle in tasks) */
void servo_release_reward(uint pin);

#endif /* SERVO_DRIVER_H */
