#include "lcd_driver.h"
#include "hardware/i2c.h"
#include <string.h>

#ifdef USE_FREERTOS
#include <FreeRTOS.h>
#include <task.h>
#endif

/* PCF8574 Pin Mapping to HD44780 LCD:
 * P0 = RS, P1 = RW, P2 = E, P3 = Backlight, P4..P7 = D4..D7
 */
#define LCD_BACKLIGHT      0x08
#define LCD_ENABLE         0x04
#define LCD_COMMAND        0x00
#define LCD_CHARACTER      0x01

/* Per-byte I2C timeout (us) so a disconnected/stuck slave can never hang the bus */
#define LCD_I2C_TIMEOUT_US 2000

static uint8_t active_i2c_addr = LCD_I2C_ADDR;
static bool    lcd_connected   = false;
static char    cached_rows[2][17];
static bool    cache_valid[2]  = { false, false };

static void lcd_delay_ms(uint32_t ms)
{
#ifdef USE_FREERTOS
    if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) {
        vTaskDelay(pdMS_TO_TICKS(ms));
        return;
    }
#endif
    sleep_ms(ms);
}

static bool lcd_i2c_write_byte(uint8_t val)
{
    if (!lcd_connected) {
        return false;
    }
    int ret = i2c_write_timeout_us(i2c0, active_i2c_addr, &val, 1, false, LCD_I2C_TIMEOUT_US);
    return ret == 1;
}

static void lcd_pulse_enable(uint8_t val)
{
    /*
     * HD44780 requires E pulse >= 450 ns and standard command settle >= 37 us.
     * At 100 kHz I2C, each 1-byte write already takes ~90 us on the wire, so
     * short busy-waits give ample margin while cutting row latency ~9x (~7-8 ms).
     */
    busy_wait_us(1);
    lcd_i2c_write_byte(val | LCD_ENABLE);
    busy_wait_us(1);
    lcd_i2c_write_byte(val & ~LCD_ENABLE);
    busy_wait_us(50);
}

static void lcd_send_nibble(uint8_t nibble_hi, uint8_t mode)
{
    uint8_t data = mode | (nibble_hi & 0xF0) | LCD_BACKLIGHT;
    lcd_i2c_write_byte(data);
    lcd_pulse_enable(data);
}

static void lcd_send_byte(uint8_t val, uint8_t mode)
{
    lcd_send_nibble(val & 0xF0, mode);
    lcd_send_nibble((uint8_t)(val << 4), mode);
}

static void lcd_invalidate_cache(void)
{
    cache_valid[0] = false;
    cache_valid[1] = false;
    cached_rows[0][0] = '\0';
    cached_rows[1][0] = '\0';
}

bool lcd_init(void)
{
    i2c_init(i2c0, 100 * 1000); /* 100 kHz standard I2C speed */
    gpio_set_function(LCD_I2C_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(LCD_I2C_SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(LCD_I2C_SDA_PIN);
    gpio_pull_up(LCD_I2C_SCL_PIN);

    lcd_invalidate_cache();
    lcd_delay_ms(50); /* Wait for HD44780 power-up */

    /* Auto-detect PCF8574T (0x27) or PCF8574AT (0x3F) with safe timeout */
    uint8_t dummy = 0;
    if (i2c_read_timeout_us(i2c0, 0x27, &dummy, 1, false, LCD_I2C_TIMEOUT_US) >= 0) {
        active_i2c_addr = 0x27;
        lcd_connected   = true;
    } else if (i2c_read_timeout_us(i2c0, 0x3F, &dummy, 1, false, LCD_I2C_TIMEOUT_US) >= 0) {
        active_i2c_addr = 0x3F;
        lcd_connected   = true;
    } else {
        /* Do not send blind writes that would stall on repeated 2 ms timeouts */
        active_i2c_addr = LCD_I2C_ADDR;
        lcd_connected   = false;
        return false;
    }

    /* HD44780 4-bit initialization sequence (datasheet 3x 0x30 then 0x20) */
    lcd_send_nibble(0x30, LCD_COMMAND);
    lcd_delay_ms(5);
    lcd_send_nibble(0x30, LCD_COMMAND);
    busy_wait_us(150);
    lcd_send_nibble(0x30, LCD_COMMAND);
    busy_wait_us(150);
    lcd_send_nibble(0x20, LCD_COMMAND); /* Switch to 4-bit interface */

    lcd_send_byte(0x28, LCD_COMMAND);   /* 2 lines, 5x8 font */
    lcd_send_byte(0x0C, LCD_COMMAND);   /* Display ON, Cursor OFF, Blink OFF */
    lcd_send_byte(0x06, LCD_COMMAND);   /* Entry mode: increment cursor */
    lcd_clear();

    return true;
}

bool lcd_is_connected(void)
{
    return lcd_connected;
}

void lcd_clear(void)
{
    lcd_invalidate_cache();
    if (!lcd_connected) {
        return;
    }
    lcd_send_byte(0x01, LCD_COMMAND);
    lcd_delay_ms(2);
}

void lcd_set_cursor(uint8_t row, uint8_t col)
{
    if (!lcd_connected) {
        return;
    }
    if (col > 15u) {
        col = 15u;
    }
    uint8_t addr = (row == 0u) ? (uint8_t)(0x80u + col) : (uint8_t)(0xC0u + col);
    lcd_send_byte(addr, LCD_COMMAND);
}

void lcd_print(const char *str)
{
    if (!lcd_connected || str == NULL) {
        return;
    }
    while (*str) {
        lcd_send_byte((uint8_t)(*str++), LCD_CHARACTER);
    }
}

void lcd_print_line(uint8_t row, const char *str)
{
    if (row > 1u || str == NULL) {
        return;
    }

    char buf[17];
    size_t len = strlen(str);
    for (size_t i = 0; i < 16u; i++) {
        buf[i] = (i < len) ? str[i] : ' ';
    }
    buf[16] = '\0';

    memcpy(cached_rows[row], buf, 17u);
    cache_valid[row] = true;

    if (!lcd_connected) {
        return;
    }
    lcd_set_cursor(row, 0);
    lcd_print(buf);
}

void lcd_update_line(uint8_t row, const char *str)
{
    if (row > 1u || str == NULL) {
        return;
    }

    char buf[17];
    size_t len = strlen(str);
    for (size_t i = 0; i < 16u; i++) {
        buf[i] = (i < len) ? str[i] : ' ';
    }
    buf[16] = '\0';

    if (cache_valid[row] && memcmp(cached_rows[row], buf, 16u) == 0) {
        return;
    }

    memcpy(cached_rows[row], buf, 17u);
    cache_valid[row] = true;

    if (!lcd_connected) {
        return;
    }
    lcd_set_cursor(row, 0);
    lcd_print(buf);
}
