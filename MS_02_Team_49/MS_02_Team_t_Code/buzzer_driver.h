#ifndef BUZZER_DRIVER_H
#define BUZZER_DRIVER_H

#include <stdbool.h>
#include <stdint.h>
#include "pico/stdlib.h"

/*
 * ============================================================================
 * BUZZER DRIVER (3-Second Authentication-Loss Warning)
 * ============================================================================
 * WIRING TO PICO W / 2 W:
 *   - (+) / SIG -> Pico GP13 (Physical Pin 17)
 *   - (-) / GND -> Pico GND  (Any GND pin)
 *   - (If 3-pin module with VCC): Connect VCC to 3V3(OUT) (Physical Pin 36)
 * ============================================================================
 */

#ifndef BUZZER_PIN
#define BUZZER_PIN 13
#endif

/* Initialize the buzzer GPIO pin (starts OFF) */
void buzzer_init(uint pin);

/* Turn the active buzzer ON (continuous beep) */
void buzzer_on(uint pin);

/* Turn the buzzer OFF (silent) */
void buzzer_off(uint pin);

/* Toggle the buzzer state */
void buzzer_toggle(uint pin);

/* Beep the buzzer for a specific duration in milliseconds (blocking helper for testing) */
void buzzer_beep_ms(uint pin, uint32_t duration_ms);

#endif /* BUZZER_DRIVER_H */

