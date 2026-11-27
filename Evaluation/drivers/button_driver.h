#ifndef BUTTON_DRIVER_H
#define BUTTON_DRIVER_H

#include <stdbool.h>
#include "pico/stdlib.h"

/*
 * ============================================================================
 * PUSHBUTTON DRIVER (System Reset / Mode Selection Button)
 * ============================================================================
 * WIRING TO PICO W / 2 W:
 *   - Leg 1 -> Pico GND  (Any GND pin)
 *   - Leg 2 -> Pico GP28 (Physical Pin 34)
 *
 * NOTE: Uses the Pico's built-in pull-up resistor (no external resistor needed).
 * ============================================================================
 */

#ifndef RESET_BUTTON_PIN
#define RESET_BUTTON_PIN 28
#endif

/* Initialize a pushbutton pin as input with internal pull-up */
void button_init(uint pin);

/* Returns true while the pushbutton is pressed down */
bool button_is_pressed(uint pin);

#endif /* BUTTON_DRIVER_H */

