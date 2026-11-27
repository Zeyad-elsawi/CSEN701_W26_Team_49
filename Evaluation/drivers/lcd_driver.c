#include "lcd_driver.h"
#include "hardware/i2c.h"
#include <string.h>
#include <stdio.h>

/* PCF8574 Pin Mapping to HD44780 LCD:
 * P0 = RS, P1 = RW, P2 = E, P3 = Backlight, P4..P7 = D4..D7
 */
#define LCD_BACKLIGHT 0x08
#define LCD_ENABLE    0x04
#define LCD_COMMAND   0x00
#define LCD_CHARACTER 0x01

static uint8_t active_i2c_addr = LCD_I2C_ADDR;
static bool    lcd_connected   = false;

/* Timeout per I2C byte transfer (2000 us = 2 ms) so main.c NEVER hangs if LCD is unplugged */
#define LCD_I2C_TIMEOUT_US 2000

static void lcd_i2c_write_byte(uint8_t val)
{
    if (!lcd_connected) {
        return;
    }
    i2c_write_timeout_us(i2c0, active_i2c_addr, &val, 1, false, LCD_I2C_TIMEOUT_US);
}

static void lcd_pulse_enable(uint8_t val)
{
    sleep_us(600);
    lcd_i2c_write_byte(val | LCD_ENABLE);
    sleep_us(600);
    lcd_i2c_write_byte(val & ~LCD_ENABLE);
    sleep_us(600);
}

static void lcd_send_byte(uint8_t val, uint8_t mode)
{
    uint8_t high_nibble = mode | (val & 0xF0) | LCD_BACKLIGHT;
    uint8_t low_nibble  = mode | ((val << 4) & 0xF0) | LCD_BACKLIGHT;

    lcd_i2c_write_byte(high_nibble);
    lcd_pulse_enable(high_nibble);
    lcd_i2c_write_byte(low_nibble);
    lcd_pulse_enable(low_nibble);
}

void lcd_init(void)
{
    i2c_init(i2c0, 100 * 1000); /* 100 kHz standard I2C speed */
    gpio_set_function(LCD_I2C_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(LCD_I2C_SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(LCD_I2C_SDA_PIN);
    gpio_pull_up(LCD_I2C_SCL_PIN);

    sleep_ms(50); /* Wait for LCD power-up */

    /* Auto-detect whether backpack is at 0x27 (PCF8574T) or 0x3F (PCF8574AT) with safe timeout */
    uint8_t dummy;
    if (i2c_read_timeout_us(i2c0, 0x27, &dummy, 1, false, LCD_I2C_TIMEOUT_US) >= 0) {
        active_i2c_addr = 0x27;
        lcd_connected   = true;
        printf("[LCD] Found PCF8574T backpack at I2C address 0x27 on GP%d/GP%d.\n",
               LCD_I2C_SDA_PIN, LCD_I2C_SCL_PIN);
    } else if (i2c_read_timeout_us(i2c0, 0x3F, &dummy, 1, false, LCD_I2C_TIMEOUT_US) >= 0) {
        active_i2c_addr = 0x3F;
        lcd_connected   = true;
        printf("[LCD] Found PCF8574AT backpack at I2C address 0x3F on GP%d/GP%d.\n",
               LCD_I2C_SDA_PIN, LCD_I2C_SCL_PIN);
    } else {
        /* Fallback: still attempt writes to default 0x27 with non-blocking timeout */
        active_i2c_addr = LCD_I2C_ADDR;
        lcd_connected   = true;
        printf("[LCD] WARNING: No ACK from 0x27 or 0x3F on GP%d (SDA)/GP%d (SCL)! "
               "Check wiring, power, and common ground. Writes will be sent blindly.\n",
               LCD_I2C_SDA_PIN, LCD_I2C_SCL_PIN);
    }

    /* HD44780 4-bit initialization sequence */
    lcd_send_byte(0x03, LCD_COMMAND);
    sleep_ms(5);
    lcd_send_byte(0x03, LCD_COMMAND);
    sleep_us(150);
    lcd_send_byte(0x03, LCD_COMMAND);
    lcd_send_byte(0x02, LCD_COMMAND); /* Switch to 4-bit interface */

    lcd_send_byte(0x28, LCD_COMMAND); /* 2 lines, 5x8 font */
    lcd_send_byte(0x0C, LCD_COMMAND); /* Display ON, Cursor OFF, Blink OFF */
    lcd_send_byte(0x06, LCD_COMMAND); /* Entry mode: increment cursor */
    lcd_clear();
}

void lcd_clear(void)
{
    lcd_send_byte(0x01, LCD_COMMAND);
    sleep_ms(2);
}

void lcd_set_cursor(uint8_t row, uint8_t col)
{
    if (col > 15) col = 15;
    uint8_t addr = (row == 0) ? (0x80 + col) : (0xC0 + col);
    lcd_send_byte(addr, LCD_COMMAND);
}

void lcd_print(const char *str)
{
    while (*str) {
        lcd_send_byte((uint8_t)(*str++), LCD_CHARACTER);
    }
}

void lcd_print_line(uint8_t row, const char *str)
{
    char buf[17];
    size_t len = strlen(str);
    for (size_t i = 0; i < 16; i++) {
        buf[i] = (i < len) ? str[i] : ' ';
    }
    buf[16] = '\0';

    lcd_set_cursor(row, 0);
    lcd_print(buf);
}

