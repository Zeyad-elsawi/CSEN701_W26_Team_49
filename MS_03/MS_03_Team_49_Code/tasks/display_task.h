#ifndef MS03_DISPLAY_TASK_H
#define MS03_DISPLAY_TASK_H

/*
 * ============================================================================
 * display_task — FreeRTOS LCD DISPLAY TASK (Owner: Member 5)
 * ============================================================================
 * Periodic task (DISPLAY_PERIOD_MS = 500 ms, vTaskDelayUntil, PRIO_DISPLAY_TASK,
 * the lowest application priority because I2C is the slowest job).
 *
 * Every period it:
 *   1. peeks the newest display_msg_t in xDisplayMailbox (length-1 mailbox the
 *      supervisor fills with xQueueOverwrite; peeking keeps it for next time),
 *   2. takes xI2cMutex and writes both rows with lcd_update_line(). The
 *      driver's row cache skips unchanged rows, so an unchanged screen costs
 *      about 0 ms instead of ~22 ms of I2C traffic.
 *
 * It is the ONLY task that talks to the I2C LCD. If the LCD was missing at
 * boot or unplugged, it retries lcd_init() every LCD_RETRY_PERIODS periods
 * (5 s), so a reconnected screen comes back on its own.
 * ============================================================================
 */

/* FreeRTOS task entry point. Create with STACK_DISPLAY_TASK / PRIO_DISPLAY_TASK.
 * `params` is unused. Never returns. */
void display_task(void *params);

#endif /* MS03_DISPLAY_TASK_H */
