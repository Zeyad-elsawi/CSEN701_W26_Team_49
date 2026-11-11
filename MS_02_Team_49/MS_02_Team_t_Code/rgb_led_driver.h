#ifndef RGB_LED_DRIVER_H
#define RGB_LED_DRIVER_H

#include <stdbool.h>
#include <stdint.h>
#include "pico/stdlib.h"

/*
 * ============================================================================
 * RGB LED MODULE DRIVER (Bio-Auth & Endgame Status Indicator)
 * ============================================================================
 * WIRING TO PICO W / 2 W:
 *   - R (Red)   -> Pico GP10 (Physical Pin 14) [via 220-330 ohm resistor if bare LED]
 *   - G (Green) -> Pico GP11 (Physical Pin 15) [via 220-330 ohm resistor if bare LED]
 *   - B (Blue)  -> Pico GP12 (Physical Pin 16) [via 220-330 ohm resistor if bare LED]
 *   - GND / (-) -> Pico GND  (for Common-Cathode RGB LED module)
 *
 * PROJECT COLOR MEANINGS:
 *   - GREEN : Capacitive Orb Active (Hand placed -> Ready to move)
 *   - RED   : Capacitive Orb Inactive (Hand removed -> Warning!)
 *   - BLUE  : Maze Endgame Reached (Winning Switch triggered!)
 * ============================================================================
 */

#ifndef RGB_RED_PIN
#define RGB_RED_PIN   10
#endif

#ifndef RGB_GREEN_PIN
#define RGB_GREEN_PIN 11
#endif

#ifndef RGB_BLUE_PIN
#define RGB_BLUE_PIN  12
#endif

typedef enum {
    RGB_COLOR_OFF = 0,
    RGB_COLOR_RED,
    RGB_COLOR_GREEN,
    RGB_COLOR_BLUE,
    RGB_COLOR_YELLOW,
    RGB_COLOR_CYAN,
    RGB_COLOR_MAGENTA,
    RGB_COLOR_WHITE
} rgb_color_t;

/* Initialize Red, Green, and Blue GPIO pins as outputs (starts OFF) */
void rgb_led_init(void);

/* Set individual R, G, B channels (true = ON, false = OFF) */
void rgb_led_set_raw(bool red_on, bool green_on, bool blue_on);

/* Set a named color directly (e.g., RGB_COLOR_GREEN, RGB_COLOR_RED, RGB_COLOR_BLUE) */
void rgb_led_set_color(rgb_color_t color);

#endif /* RGB_LED_DRIVER_H */

