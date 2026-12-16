#ifndef MOTOR_DRIVER_H
#define MOTOR_DRIVER_H

#include <stdbool.h>
#include <stdint.h>
#include "pico/stdlib.h"

/*
 * ============================================================================
 * DUAL DC MOTOR DRIVER (L298N H-Bridge for 2WD Mobile Robot Car) — MS_03
 * ============================================================================
 * FOLLOWS TUTORIAL 4 STRICTLY:
 *   - Valid RP2040/RP2350 PWM clock dividers (clamped to [1.0, 255.9375]):
 *       * IN1..IN4 (GP2..GP5): 2.5 kHz PWM (DIV = 234.375 @ 150 MHz)
 *         (Fixes MS_02 1 kHz bug where DIV = 585.9 overflowed the 8-bit field)
 *       * ENA/ENB  (GP10/GP11): 20 kHz PWM (DIV = 29.3 @ 150 MHz)
 *   - True 100% duty cycle when speed == MOTOR_SPEED_MAX (CC = TOP + 1 = 256)
 *   - 1 ms electrical dead-time (PWM = 0) before flipping H-bridge direction
 *     (uses vTaskDelay when FreeRTOS scheduler is running)
 *
 * WIRING TO PICO W / 2 W (verified on Team 49 car):
 *   Left Motor:
 *     - Direction inputs     -> Pico GP4 (fwd, Pin 6) + GP3 (rev, Pin 5)
 *     - ENA (Optional PWM)   -> Pico GP10 (Physical Pin 14, PWM Slice 5A)
 *   Right Motor:
 *     - Direction inputs     -> Pico GP2 (fwd, Pin 4) + GP5 (rev, Pin 7)
 *     - ENB (Optional PWM)   -> Pico GP11 (Physical Pin 15, PWM Slice 5B)
 *   Power & Ground:
 *     - Battery (+)          -> L298N 12V / Vs screw terminal
 *     - Battery (-)          -> L298N GND screw terminal AND Pico GND (Common GND!)
 *     - L298N +5V terminal   -> DO NOT CONNECT TO PICO!
 * ============================================================================
 */

/* Left Motor Pins: GP5 (fwd) + GP4 (rev) — verified on car */
#ifndef MOTOR_LEFT_PWM_PIN
#define MOTOR_LEFT_PWM_PIN   10  /* ENA: GP10 (PWM Slice 5A) */
#endif
#ifndef MOTOR_LEFT_DIR_PIN1
#define MOTOR_LEFT_DIR_PIN1  5   /* forward input: GP5 (PWM Slice 2B) */
#endif
#ifndef MOTOR_LEFT_DIR_PIN2
#define MOTOR_LEFT_DIR_PIN2  4   /* reverse input: GP4 (PWM Slice 2A) */
#endif

/* Right Motor Pins: GP3 (fwd) + GP2 (rev) — verified on car */
#ifndef MOTOR_RIGHT_PWM_PIN
#define MOTOR_RIGHT_PWM_PIN  11  /* ENB: GP11 (PWM Slice 5B) */
#endif
#ifndef MOTOR_RIGHT_DIR_PIN1
#define MOTOR_RIGHT_DIR_PIN1 3   /* forward input: GP3 (PWM Slice 1B) */
#endif
#ifndef MOTOR_RIGHT_DIR_PIN2
#define MOTOR_RIGHT_DIR_PIN2 2   /* reverse input: GP2 (PWM Slice 1A) */
#endif

#define MOTOR_SPEED_MAX      255u

/* Initialize both Left and Right H-bridge channels and hardware PWM */
void motor_init(void);

/* Tutorial 4 API: Control Left motor (speed 0..255, forward = true/false) */
void motor_left_control(uint16_t speed, bool forward);

/* Tutorial 4 API: Control Right motor (speed 0..255, forward = true/false) */
void motor_right_control(uint16_t speed, bool forward);

/* Legacy single-call compatibility with Tutorial 4 Slide 28 (drives both motors together) */
void motor_control(uint16_t speed, bool forward);

/* Signed differential drive (-255..+255 per wheel) for MS_03 straight-line trim */
void car_drive(int16_t left_speed, int16_t right_speed);

/* Runtime straight-line wheel PWM trim (0..255 per wheel; defaults to DRIVE_LEFT_PWM / DRIVE_RIGHT_PWM) */
void motor_set_trim(uint16_t left_pwm, uint16_t right_pwm);
void motor_get_trim(uint16_t *left_pwm, uint16_t *right_pwm);

/* High-level 2WD Car Grid Movements */
void car_move_forward(uint16_t speed);
void car_move_backward(uint16_t speed);
void car_turn_left(uint16_t speed);
void car_turn_right(uint16_t speed);
void car_stop(void);

#endif /* MOTOR_DRIVER_H */
