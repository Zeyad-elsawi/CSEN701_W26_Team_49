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
 * YOUR PART: JF-0530B push/pull SOLENOID, 12 VDC, ~1 A, 10 mm stroke.
 *   Energized  (hold)    = plunger is pulled in.
 *   De-energized (release) = spring pushes the plunger back out.
 *   It draws ~1 A: NEVER connect it to a Pico pin. Use the relay + external supply.
 *
 * WIRING:
 *   1. Relay control side (to Pico — 3.3V Active-LOW):
 *      - Relay VCC -> Pico 3V3(OUT) (3.3V, Physical Pin 36)
 *      - Relay GND -> Pico GND
 *      - Relay IN  -> Pico GP21 (Physical Pin 27)
 *        (GP21 = LOW 0V -> Green LED ON + Relay closes COM-to-NO;
 *         GP21 = HIGH 3.3V -> 3.3V - 3.3V = 0V -> Green LED OFF + Relay opens)
 *   2. Relay switch side (solenoid power, SEPARATE from the Pico):
 *      - Supply (+) -> Relay COM
 *      - Relay NO   -> Solenoid wire 1
 *      - Solenoid wire 2 -> Supply (-)   (solenoid has no polarity)
 *      - Supply (-) also to Pico GND (common ground)
 *   3. Flyback diode (1N4007) across the solenoid wires, stripe toward supply (+).
 *      It absorbs the voltage spike when the coil switches off.
 *   Duty cycle: keep it energized only as long as needed; it heats up. * ============================================================================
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

