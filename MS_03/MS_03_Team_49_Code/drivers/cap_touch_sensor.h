#ifndef CAP_TOUCH_SENSOR_H
#define CAP_TOUCH_SENSOR_H

#include <stdbool.h>
#include <stdint.h>
#include "pico/stdlib.h"

/*
 * ============================================================================
 * CAPACITIVE TOUCH SENSOR DRIVER (Bio-Authentication Orb - TTP223) — MS_03
 * ============================================================================
 * WIRING TO PICO W / 2 W:
 *   - VCC  -> Pico 3V3(OUT) (Physical Pin 36)  [CRITICAL: Use 3.3V, NOT 5V!]
 *   - GND  -> Pico GND      (Any GND pin, e.g., Physical Pin 38)
 *   - I/O  -> Pico GP15     (Physical Pin 20)
 *
 * MS_03 ENHANCEMENT:
 *   Added non-blocking debounce & edge detection (cap_touch_sample) for
 *   periodic RTOS polling (e.g., sensor_task every 20 ms).
 * ============================================================================
 */

/* Default GPIO pin; can be overridden via compiler flag -DCAP_TOUCH_PIN=x */
#ifndef CAP_TOUCH_PIN
#define CAP_TOUCH_PIN              15
#endif

/* Consecutive identical samples required before accepting a state change */
#ifndef CAP_TOUCH_DEBOUNCE_COUNT
#define CAP_TOUCH_DEBOUNCE_COUNT   2u   /* 2 x 20 ms = 40 ms debounce */
#endif

typedef enum {
    CAP_TOUCH_EVENT_NONE     = 0,
    CAP_TOUCH_EVENT_ACTIVATED,          /* Hand placed on orb (rising edge) */
    CAP_TOUCH_EVENT_RELEASED            /* Hand removed from orb (falling edge) */
} cap_touch_event_t;

/* Initialize the capacitive touch sensor pin and sync debounce state */
void cap_touch_init(uint pin);

/* Raw instantaneous read: returns true while pin is at active level */
bool cap_touch_is_active(uint pin);

/* Non-blocking debounced poll: call periodically from sensor_task */
cap_touch_event_t cap_touch_sample(uint pin);

/* Returns the current debounced state (true = hand on orb) */
bool cap_touch_get_stable(void);

#endif /* CAP_TOUCH_SENSOR_H */
