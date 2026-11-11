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
 *     - ENA (Remove jumper!) -> Pico GP8  (Physical Pin 11, PWM Slice 4A)
 *     - IN1                  -> Pico GP6  (Physical Pin 9)
 *     - IN2                  -> Pico GP7  (Physical Pin 10)
 *   Right Motor (Channel B on L298N):
 *     - ENB (Remove jumper!) -> Pico GP9  (Physical Pin 12, PWM Slice 4B)
 *     - IN3                  -> Pico GP19 (Physical Pin 25)
 *     - IN4                  -> Pico GP20 (Physical Pin 26)
 *   Power & Ground:
 *     - Battery (+)          -> L298N 12V / Vs screw terminal
 *     - Battery (-)          -> L298N GND screw terminal AND Pico GND (Common GND!)
 *     - L298N +5V terminal   -> DO NOT CONNECT TO PICO!
 * ============================================================================
 */

/* Left Motor (Motor A) Pins */
#ifndef MOTOR_LEFT_PWM_PIN
#define MOTOR_LEFT_PWM_PIN   8   /* ENA: PWM Slice 4A */
#endif
#ifndef MOTOR_LEFT_DIR_PIN1
#define MOTOR_LEFT_DIR_PIN1  6   /* IN1 */
#endif
#ifndef MOTOR_LEFT_DIR_PIN2
#define MOTOR_LEFT_DIR_PIN2  7   /* IN2 */
#endif

/* Right Motor (Motor B) Pins */
#ifndef MOTOR_RIGHT_PWM_PIN
#define MOTOR_RIGHT_PWM_PIN  9   /* ENB: PWM Slice 4B */
#endif
#ifndef MOTOR_RIGHT_DIR_PIN1
#define MOTOR_RIGHT_DIR_PIN1 19  /* IN3 */
#endif
#ifndef MOTOR_RIGHT_DIR_PIN2
#define MOTOR_RIGHT_DIR_PIN2 20  /* IN4 */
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

