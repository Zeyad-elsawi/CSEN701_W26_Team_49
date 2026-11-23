#ifndef CAP_TOUCH_SENSOR_H
#define CAP_TOUCH_SENSOR_H

#include <stdbool.h>
#include "pico/stdlib.h"

/*
 * ============================================================================
 * CAPACITIVE TOUCH SENSOR DRIVER (Bio-Authentication Orb - TTP223 Module)
 * ============================================================================
 * WIRING TO PICO W / 2 W:
 *   - VCC  -> Pico 3V3(OUT) (Physical Pin 36)  [CRITICAL: Use 3.3V, NOT 5V!]
 *   - GND  -> Pico GND      (Any GND pin, e.g., Physical Pin 38)
 *   - I/O  -> Pico GP15     (Physical Pin 20)
 * ============================================================================
 */

/* Default GPIO pin; can be overridden via compiler flag -DCAP_TOUCH_PIN=x */
#ifndef CAP_TOUCH_PIN
#define CAP_TOUCH_PIN 15
#endif

/* Initialize the capacitive touch sensor pin as a digital input */
void cap_touch_init(uint pin);

/* Returns true while a hand/finger is touching the capacitive orb */
bool cap_touch_is_active(uint pin);

#endif /* CAP_TOUCH_SENSOR_H */

