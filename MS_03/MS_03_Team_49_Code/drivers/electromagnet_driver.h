#ifndef ELECTROMAGNET_DRIVER_H
#define ELECTROMAGNET_DRIVER_H

#include <stdbool.h>
#include "pico/stdlib.h"

/*
 * ============================================================================
 * ELECTROMAGNET / SOLENOID + RELAY DRIVER (Reward Plate Hold & Release) — MS_03
 * ============================================================================
 * WHY A RELAY?
 *   An electromagnet / solenoid draws heavy current (~1 A at 12 V). A Pico
 *   GPIO pin can only supply ~16 mA. The Pico GPIO drives the Relay IN pin,
 *   and the Relay switches the separate 12 V supply to the coil safely.
 *
 * WIRING (confirmed Active-HIGH on Team 49's relay module):
 *   1. Relay control side (to Pico — Active-HIGH):
 *      - Relay VCC -> Pico 3V3(OUT) (3.3 V, Physical Pin 36) or VBUS (5 V, Pin 40)
 *      - Relay GND -> Pico GND
 *      - Relay IN  -> Pico GP21 (Physical Pin 27)
 *        (GP21 = HIGH 3.3 V -> Relay closes COM-to-NO = ENERGIZED / HOLD)
 *        (GP21 = LOW  0 V   -> Relay opens  COM-to-NO = DE-ENERGIZED / RELEASE)
 *   2. Relay switch side (SEPARATE 12 V supply):
 *      - Supply (+) -> Relay COM
 *      - Relay NO   -> Coil wire 1
 *      - Coil wire 2 -> Supply (-)  (also tied to Pico GND for common ground)
 *   3. Flyback diode (1N4007) across coil wires, stripe toward Supply (+).
 *
 * MS_03 GAME SEMANTICS (Decision L2):
 *   - During gameplay & after Reset: electromagnet_hold()    (HIGH -> energized = holds plate)
 *   - On verified win (limit + cam): electromagnet_release() (LOW  -> de-energized = drops plate)
 *
 * NOTE: Override -DELECTROMAGNET_RELAY_ACTIVE_LOW=1 in CMakeLists.txt only if
 *       you ever swap to an Active-LOW relay module.
 * ============================================================================
 */

#ifndef ELECTROMAGNET_RELAY_PIN
#define ELECTROMAGNET_RELAY_PIN        21
#endif

#ifndef ELECTROMAGNET_RELAY_ACTIVE_LOW
#define ELECTROMAGNET_RELAY_ACTIVE_LOW 0   /* 0 = Active-HIGH (confirmed on hardware), 1 = Active-LOW */
#endif

/* Initialize relay pin glitch-free; starts de-energized (released) */
void electromagnet_init(uint pin);

/* Initialize relay pin glitch-free with explicit initial state (true = energized/holding) */
void electromagnet_init_state(uint pin, bool start_holding);

/* Energize the coil (close relay COM-to-NO) to HOLD the metallic reward plate */
void electromagnet_hold(uint pin);

/* De-energize the coil (open relay COM-to-NO) to DROP/RELEASE the reward plate */
void electromagnet_release(uint pin);

/* Returns true if the coil is currently energized (holding) */
bool electromagnet_is_holding(uint pin);

#endif /* ELECTROMAGNET_DRIVER_H */
