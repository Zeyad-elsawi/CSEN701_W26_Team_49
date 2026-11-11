#ifndef MOTOR_DRIVER_H
#define MOTOR_DRIVER_H

#include <stdbool.h>
#include <stdint.h>
#include "pico/stdlib.h"

/*
 * ============================================================================
 * DUAL DC MOTOR DRIVER (L298N H-Bridge for 2WD Mobile Robot Car)
 * ============================================================================
 * FOLLOWS TUTORIAL 4 STRICTLY:
 *   - 20 kHz PWM frequency (above human hearing, safe for L298N switching)
 *   - 1 ms electrical dead-time (PWM = 0) before flipping IN1/IN2 direction
 *   - Supports both single-motor control and synchronized 2-wheel car movements
 *     (Forward, Backward, Turn Left, Turn Right, Stop)
 *
 * WIRING TO PICO W / 2 W:
 *   Left Motor (Channel A on L298N):
 *     - IN1                  -> Pico GP2  (Physical Pin 4)
 *     - IN2                  -> Pico GP3  (Physical Pin 5)
 *     - ENA (Optional PWM)   -> Pico GP10 (Physical Pin 14, PWM Slice 5A)
 *   Right Motor (Channel B on L298N):
 *     - IN3                  -> Pico GP4  (Physical Pin 6)
 *     - IN4                  -> Pico GP5  (Physical Pin 7)
 *     - ENB (Optional PWM)   -> Pico GP11 (Physical Pin 15, PWM Slice 5B)
 *   Power & Ground:
 *     - Battery (+)          -> L298N 12V / Vs screw terminal
 *     - Battery (-)          -> L298N GND screw terminal AND Pico GND (Common GND!)
 *     - L298N +5V terminal   -> DO NOT CONNECT TO PICO!
 * ============================================================================
 */

/* Left Motor (Motor A) Pins */
#ifndef MOTOR_LEFT_PWM_PIN
#define MOTOR_LEFT_PWM_PIN   10  /* ENA: GP10 (PWM Slice 5A) */
#endif
#ifndef MOTOR_LEFT_DIR_PIN1
#define MOTOR_LEFT_DIR_PIN1  2   /* IN1: GP2 */
#endif
#ifndef MOTOR_LEFT_DIR_PIN2
#define MOTOR_LEFT_DIR_PIN2  3   /* IN2: GP3 */
#endif

/* Right Motor (Motor B) Pins */
#ifndef MOTOR_RIGHT_PWM_PIN
#define MOTOR_RIGHT_PWM_PIN  11  /* ENB: GP11 (PWM Slice 5B) */
#endif
#ifndef MOTOR_RIGHT_DIR_PIN1
#define MOTOR_RIGHT_DIR_PIN1 4   /* IN3: GP4 */
#endif
#ifndef MOTOR_RIGHT_DIR_PIN2
#define MOTOR_RIGHT_DIR_PIN2 5   /* IN4: GP5 */
#endif

#define MOTOR_SPEED_MAX      255u

/* Initialize both Left and Right H-bridge channels and 20 kHz PWM */
void motor_init(void);

/* Tutorial 4 API: Control Left motor (speed 0..255, forward = true/false) */
void motor_left_control(uint16_t speed, bool forward);

/* Tutorial 4 API: Control Right motor (speed 0..255, forward = true/false) */
void motor_right_control(uint16_t speed, bool forward);

/* Legacy single-call compatibility with Tutorial 4 Slide 28 (drives both motors together) */
void motor_control(uint16_t speed, bool forward);

/* High-level 2WD Car Grid Movements */
void car_move_forward(uint16_t speed);
void car_move_backward(uint16_t speed);
void car_turn_left(uint16_t speed);
void car_turn_right(uint16_t speed);
void car_stop(void);

#endif /* MOTOR_DRIVER_H */

