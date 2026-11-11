#ifndef LCD_DRIVER_H
#define LCD_DRIVER_H

#include <stdint.h>
#include "pico/stdlib.h"

/*
 * ============================================================================
 * I2C 1602 LCD MODULE DRIVER (HW-61 / PCF8574T 4-Pin I2C Backpack)
 * ============================================================================
 * WIRING TO PICO W / 2 W (Only 4 Wires!):
 *   - GND -> Pico GND      (Any GND pin, e.g., Physical Pin 38)
 *   - VCC -> Pico VBUS     (5V, Physical Pin 40)
 *   - SDA -> Pico GP4      (Physical Pin 6, I2C0 SDA)
 *   - SCL -> Pico GP5      (Physical Pin 7, I2C0 SCL)
 *
 * NOTE: The PCF8574T chip on your HW-61 adapter uses I2C address 0x27
 *       (or 0x3F on PCF8574AT variants; the driver auto-detects both!).
 * ============================================================================
 */

#ifndef LCD_I2C_SDA_PIN
#define LCD_I2C_SDA_PIN 4   /* GP4 = I2C0 SDA (Physical Pin 6) */
#endif

#ifndef LCD_I2C_SCL_PIN
#define LCD_I2C_SCL_PIN 5   /* GP5 = I2C0 SCL (Physical Pin 7) */
#endif

#ifndef LCD_I2C_ADDR
#define LCD_I2C_ADDR    0x27
#endif

/* Initialize I2C0 and configure the 16x2 LCD in 4-bit mode with backlight ON */
void lcd_init(void);

/* Clear the entire LCD screen and return cursor to (0, 0) */
void lcd_clear(void);

/* Move the cursor to (row: 0 or 1, col: 0..15) */
void lcd_set_cursor(uint8_t row, uint8_t col);

/* Print a null-terminated string starting at the current cursor position */
void lcd_print(const char *str);

/* Helper: Print a full 16-char padded line on row 0 or row 1 without flicker */
void lcd_print_line(uint8_t row, const char *str);

#endif /* LCD_DRIVER_H */

