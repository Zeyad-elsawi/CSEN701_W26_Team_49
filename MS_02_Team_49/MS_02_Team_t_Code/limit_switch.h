#ifndef LIMIT_SWITCH_H
#define LIMIT_SWITCH_H

#include <stdbool.h>
#include "pico/stdlib.h"

/*
 * ============================================================================
 * ROLLER LEVER LIMIT SWITCH DRIVER (Maze Endgame Winning Switch)
 * ============================================================================
 * WIRING TO PICO W / 2 W:
 *   - COM (Common terminal)        -> Pico GND (Any GND pin)
 *   - NO  (Normally Open terminal) -> Pico GP17 (Physical Pin 22)
 *   - NC  (Normally Closed)        -> Leave unconnected
 *
 * NOTE: Internal pull-up resistor is enabled in software, so you do NOT need
 *       an external resistor on the breadboard!
 * ============================================================================
 */

#ifndef LIMIT_SWITCH_PIN
#define LIMIT_SWITCH_PIN 17
#endif

/* Initialize the limit switch pin with internal pull-up resistor */
void limit_switch_init(uint pin);

/* Returns true while the limit switch lever is pressed/triggered by the car */
bool limit_switch_is_triggered(uint pin);

#endif /* LIMIT_SWITCH_H */

