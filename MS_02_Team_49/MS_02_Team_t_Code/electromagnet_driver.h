#ifndef ELECTROMAGNET_DRIVER_H
#define ELECTROMAGNET_DRIVER_H

#include <stdbool.h>
#include "pico/stdlib.h"

/*
 * ============================================================================
 * ELECTROMAGNET + RELAY DRIVER (Reward Plate Hold & Release)
 * ============================================================================
 * WHY A RELAY?
 *   An electromagnet draws heavy current (hundreds of mA at 5V/12V). A Pico
 *   GPIO pin can only supply a tiny ~16 mA! So the Pico GPIO sends a safe
 *   control signal to the Relay's "IN" pin, and the Relay acts like a heavy-duty
 *   mechanical switch that turns the battery power to the electromagnet ON/OFF.
 *
 * WIRING:
 *   1. Relay Control Side (To Pico):
 *      - Relay VCC -> Pico VBUS (5V, Physical Pin 40)
 *      - Relay GND -> Pico GND  (Common GND)
 *      - Relay IN  -> Pico GP21 (Physical Pin 27)
 *   2. Relay High-Power Switch Side (To Electromagnet & Battery):
 *      - Battery (+)          -> Relay COM (Common screw terminal)
 *      - Relay NO (Norm Open) -> Electromagnet (+) red wire
 *      - Electromagnet (-)    -> Battery (-)
 * ============================================================================
 */

#ifndef ELECTROMAGNET_RELAY_PIN
#define ELECTROMAGNET_RELAY_PIN 21
#endif

/* Initialize the relay control pin (starts energized/holding or de-energized) */
void electromagnet_init(uint pin);

/* Energize the electromagnet to HOLD the metallic reward plate */
void electromagnet_hold(uint pin);

/* De-energize the electromagnet to DROP/RELEASE the metallic reward plate */
void electromagnet_release(uint pin);

/* Returns true if the electromagnet is currently energized (holding plate) */
bool electromagnet_is_holding(uint pin);

#endif /* ELECTROMAGNET_DRIVER_H */

