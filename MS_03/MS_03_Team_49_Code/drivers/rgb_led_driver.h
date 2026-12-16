#ifndef RGB_LED_DRIVER_H
#define RGB_LED_DRIVER_H

#include <stdbool.h>
#include <stdint.h>
#include "pico/stdlib.h"

/*
 * ============================================================================
 * RGB LED MODULE DRIVER (Bio-Auth & Endgame Status Indicator) — MS_03
 * ============================================================================
 * WIRING TO PICO W / 2 W:
 *   - R (Red)   -> Pico GP7 (Physical Pin 10) [via 220-330 ohm resistor if bare LED]
 *   - G (Green) -> Pico GP9 (Physical Pin 12) [swapped to match Team 49 R-GND-B-G LED]
 *   - B (Blue)  -> Pico GP8 (Physical Pin 11) [swapped to match Team 49 R-GND-B-G LED]
 *   - GND / (-) -> Pico GND (for Common-Cathode RGB LED module)
 *
 * PROJECT COLOR MEANINGS:
 *   - GREEN : Capacitive Orb Active (Hand placed -> Ready to move)
 *   - RED   : Capacitive Orb Inactive (Hand removed -> Warning!)
 *   - BLUE  : Maze Endgame Reached (Winning Switch + Camera confirmed!)
 * ============================================================================
 */

#ifndef RGB_RED_PIN
#define RGB_RED_PIN   7
#endif

#ifndef RGB_GREEN_PIN
#define RGB_GREEN_PIN 9
#endif

#ifndef RGB_BLUE_PIN
#define RGB_BLUE_PIN  8
#endif

#ifndef RGB_ACTIVE_HIGH
#define RGB_ACTIVE_HIGH 1   /* 1 = Common-Cathode (HIGH = ON), 0 = Common-Anode */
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

/* Returns the last color set via rgb_led_set_color() */
rgb_color_t rgb_led_get_color(void);

#endif /* RGB_LED_DRIVER_H */
