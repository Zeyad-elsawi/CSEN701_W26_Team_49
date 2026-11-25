#ifndef BUTTON_DRIVER_H
#define BUTTON_DRIVER_H

#include <stdbool.h>
#include <stdint.h>
#include "pico/stdlib.h"

/*
 * ============================================================================
 * PUSHBUTTON DRIVER (System Reset Button) — MS_03
 * ============================================================================
 * WIRING TO PICO W / 2 W:
 *   - Leg 1 -> Pico GND  (Any GND pin)
 *   - Leg 2 -> Pico GP28 (Physical Pin 34)
 *
 * NOTE: Uses the Pico's built-in pull-up resistor (no external resistor needed).
 *
 * MS_03 ENHANCEMENT:
 *   Added non-blocking debounce & edge detection (button_sample) so pressing
 *   Reset fires exactly one clean event in sensor_task.
 * ============================================================================
 */

#ifndef RESET_BUTTON_PIN
#define RESET_BUTTON_PIN        28
#endif

#ifndef BUTTON_DEBOUNCE_COUNT
#define BUTTON_DEBOUNCE_COUNT   2u   /* 2 x 20 ms = 40 ms debounce */
#endif

typedef enum {
    BUTTON_EVENT_NONE     = 0,
    BUTTON_EVENT_PRESSED,            /* Button just pressed (rising edge) */
    BUTTON_EVENT_RELEASED            /* Button just released (falling edge) */
} button_event_t;

/* Initialize a pushbutton pin as input with internal pull-up */
void button_init(uint pin);

/* Raw instantaneous read: returns true while the pushbutton is pressed down */
bool button_is_pressed(uint pin);

/* Non-blocking debounced poll: call periodically from sensor_task */
button_event_t button_sample(uint pin);

/* Returns the current debounced state (true = pressed) */
bool button_get_stable(void);

#endif /* BUTTON_DRIVER_H */
