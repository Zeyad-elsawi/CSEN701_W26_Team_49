#ifndef LCD_DRIVER_H
#define LCD_DRIVER_H

#include <stdbool.h>
#include <stdint.h>
#include "pico/stdlib.h"

/*
 * ============================================================================
 * I2C 1602 LCD MODULE DRIVER (HW-61 / PCF8574T 4-Pin I2C Backpack) — MS_03
 * ============================================================================
 * WIRING TO PICO W / 2 W (Only 4 Wires!):
 *   - GND -> Pico GND      (Any GND pin, e.g., Physical Pin 38)
 *   - VCC -> Pico VBUS     (5V, Physical Pin 40)
 *   - SDA -> Pico GP0      (Physical Pin 1, I2C0 SDA)
 *   - SCL -> Pico GP1      (Physical Pin 2, I2C0 SCL)
 *
 * MS_03 IMPROVEMENTS OVER MS_02:
 *   - No printf() inside HAL (keeps USB-serial Laptop <-> Pico protocol clean)
 *   - Fast HD44780 enable timing (~7-8 ms per 16-char row instead of ~65 ms)
 *   - If no backpack ACKs at 0x27 or 0x3F, marks LCD disconnected so writes
 *     return immediately instead of stalling on repeated 2 ms I2C timeouts
 *   - Built-in dirty-line cache (lcd_update_line) to skip unchanged rows
 *   - RTOS-friendly: multi-ms delays use vTaskDelay when scheduler is running
 *   - Note: In FreeRTOS, call LCD functions ONLY from display_task (or protect
 *           with the I2C mutex).
 * ============================================================================
 */

#ifndef LCD_I2C_SDA_PIN
#define LCD_I2C_SDA_PIN 0   /* GP0 = I2C0 SDA (Physical Pin 1) */
#endif

#ifndef LCD_I2C_SCL_PIN
#define LCD_I2C_SCL_PIN 1   /* GP1 = I2C0 SCL (Physical Pin 2) */
#endif

#ifndef LCD_I2C_ADDR
#define LCD_I2C_ADDR    0x27
#endif

/* Initialize I2C0 and configure 16x2 LCD in 4-bit mode; returns true if backpack ACKed */
bool lcd_init(void);

/* Returns true if an I2C LCD backpack was detected during lcd_init() */
bool lcd_is_connected(void);

/* Clear the entire LCD screen, invalidate row cache, and return cursor to (0, 0) */
void lcd_clear(void);

/* Move the cursor to (row: 0 or 1, col: 0..15) */
void lcd_set_cursor(uint8_t row, uint8_t col);

/* Print a null-terminated string starting at the current cursor position */
void lcd_print(const char *str);

/* Print a full 16-char padded line on row 0 or row 1 unconditionally */
void lcd_print_line(uint8_t row, const char *str);

/* Print a 16-char padded line ONLY if the row text changed since last update */
void lcd_update_line(uint8_t row, const char *str);

#endif /* LCD_DRIVER_H */
