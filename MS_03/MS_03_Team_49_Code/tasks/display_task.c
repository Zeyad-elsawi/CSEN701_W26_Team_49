/*
 * ============================================================================
 * display_task.c — FreeRTOS LCD DISPLAY TASK (Owner: Member 5)
 * ============================================================================
 * See display_task.h for the behaviour. Rules followed (Tutorial 7, A9):
 *   - periodic with vTaskDelayUntil, lowest priority (longest job)
 *   - the I2C bus is used only while holding xI2cMutex
 *   - never blocks on a queue while holding the mutex (peek is non-blocking)
 * ============================================================================
 */

#include "display_task.h"

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"

#include "rtos_objects.h"
#include "sm_types.h"
#include "config.h"

#include "lcd_driver.h"

/* Longest wait for the I2C mutex. Nobody else holds it today, so this only
 * matters if another I2C user is added later; then we skip one refresh. */
#define DISPLAY_I2C_WAIT_MS   100u

/* Retry a missing LCD every 10 x 500 ms = 5 s. */
#define LCD_RETRY_PERIODS     10u

/* Try to bring back an LCD that was missing at boot or unplugged.
 * lcd_init() also clears the row cache, so the next update rewrites both rows. */
static void lcd_retry_if_missing(uint32_t *periods_offline)
{
    if (xSemaphoreTake(xI2cMutex, pdMS_TO_TICKS(DISPLAY_I2C_WAIT_MS)) != pdTRUE) {
        return;
    }

    if (lcd_is_connected()) {
        *periods_offline = 0u;
    } else if (++(*periods_offline) >= LCD_RETRY_PERIODS) {
        *periods_offline = 0u;
        (void) lcd_init();
    }

    (void) xSemaphoreGive(xI2cMutex);
}

static void show_latest_message(void)
{
    display_msg_t msg;

    if (xQueuePeek(xDisplayMailbox, &msg, 0) != pdPASS) {
        return;   /* supervisor has not posted anything yet: keep boot text */
    }

    /* Never trust the terminator: each row is at most 16 visible characters. */
    msg.row0[sizeof msg.row0 - 1u] = '\0';
    msg.row1[sizeof msg.row1 - 1u] = '\0';

    if (xSemaphoreTake(xI2cMutex, pdMS_TO_TICKS(DISPLAY_I2C_WAIT_MS)) != pdTRUE) {
        return;   /* bus busy: try again next period */
    }

    lcd_update_line(0u, msg.row0);
    lcd_update_line(1u, msg.row1);

    (void) xSemaphoreGive(xI2cMutex);
}

void display_task(void *params)
{
    (void) params;
    uint32_t periods_offline = 0u;
    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(DISPLAY_PERIOD_MS));
        RTOS_JOB_BEGIN();

        lcd_retry_if_missing(&periods_offline);
        show_latest_message();

        RTOS_JOB_END(RTOS_TASK_DISPLAY);
    }
}
