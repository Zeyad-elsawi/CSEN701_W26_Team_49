#ifndef BUZZER_DRIVER_H
#define BUZZER_DRIVER_H

#include <stdbool.h>
#include <stdint.h>
#include "pico/stdlib.h"

/*
 * ============================================================================
 * BUZZER DRIVER (3-Second Authentication-Loss Warning) — MS_03
 * ============================================================================
 * Team 49 uses a 2-LEG PASSIVE piezo buzzer: it only makes sound while its
 * signal pin is driven with an oscillating tone (PWM), unlike a 3-pin active
 * buzzer module which just needs a steady HIGH. GP6 is driven as a ~2 kHz
 * PWM tone internally; buzzer_on()/buzzer_off() just start/stop that tone.
 *
 * WIRING TO PICO W / 2 W:
 *   - Leg 1 (either polarity) -> Pico GP6  (Physical Pin 9, PWM Slice 3A)
 *   - Leg 2 (either polarity) -> Pico GND  (Any GND pin)
 *
 * RTOS NOTE (MS_03):
 *   Use non-blocking buzzer_on() / buzzer_off() driven by feedback_task or a
 *   FreeRTOS software timer. Avoid buzzer_beep_ms() inside time-critical tasks.
 * ============================================================================
 */

#ifndef BUZZER_PIN
#define BUZZER_PIN 6
#endif

/* Initialize the buzzer GPIO pin with ~2 kHz PWM (starts silent) */
void buzzer_init(uint pin);

/* Change the buzzer tone frequency in Hz (safely clamped to valid PWM divider range) */
void buzzer_set_tone(uint pin, uint32_t freq_hz);

/* Turn the passive PWM buzzer tone ON (50% duty square wave) */
void buzzer_on(uint pin);

/* Turn the buzzer OFF (silent) */
void buzzer_off(uint pin);

/* Toggle the buzzer state */
void buzzer_toggle(uint pin);

/* Returns true if the buzzer tone is currently playing */
bool buzzer_is_active(void);

/* Blocking helper for standalone tests only (uses vTaskDelay under FreeRTOS) */
void buzzer_beep_ms(uint pin, uint32_t duration_ms);

#endif /* BUZZER_DRIVER_H */
