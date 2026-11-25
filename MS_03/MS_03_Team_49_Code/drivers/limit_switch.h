#ifndef LIMIT_SWITCH_H
#define LIMIT_SWITCH_H

#include <stdbool.h>
#include <stdint.h>
#include "pico/stdlib.h"

/*
 * ============================================================================
 * ROLLER LEVER LIMIT SWITCH DRIVER (Maze Endgame Winning Switch) — MS_03
 * ============================================================================
 * WIRING TO PICO W / 2 W:
 *   - COM (Common terminal)        -> Pico GND (Any GND pin)
 *   - NO  (Normally Open terminal) -> Pico GP16 (Physical Pin 21)
 *   - NC  (Normally Closed)        -> Leave unconnected
 *
 * NOTE: Internal pull-up resistor is enabled in software, so no external
 *       resistor is needed on the breadboard.
 *
 * MS_03 ENHANCEMENT:
 *   Added non-blocking debounce & edge detection (limit_switch_sample) so
 *   mechanical contact bounce cannot cause double triggers in sensor_task.
 * ============================================================================
 */

#ifndef LIMIT_SWITCH_PIN
#define LIMIT_SWITCH_PIN            16
#endif

#ifndef LIMIT_SWITCH_DEBOUNCE_COUNT
#define LIMIT_SWITCH_DEBOUNCE_COUNT 2u   /* 2 x 20 ms = 40 ms debounce */
#endif

typedef enum {
    LIMIT_SWITCH_EVENT_NONE      = 0,
    LIMIT_SWITCH_EVENT_TRIGGERED,        /* Switch just pressed (rising edge) */
    LIMIT_SWITCH_EVENT_RELEASED          /* Switch just released (falling edge) */
} limit_switch_event_t;

/* Initialize the limit switch pin with internal pull-up and sync debounce state */
void limit_switch_init(uint pin);

/* Raw instantaneous read: returns true while the switch lever is pressed */
bool limit_switch_is_triggered(uint pin);

/* Non-blocking debounced poll: call periodically from sensor_task */
limit_switch_event_t limit_switch_sample(uint pin);

/* Returns the current debounced state (true = triggered) */
bool limit_switch_get_stable(void);

#endif /* LIMIT_SWITCH_H */
