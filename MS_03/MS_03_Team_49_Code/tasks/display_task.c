/*
 * ============================================================================
 * display_task.c — STUB (Owner: Member 5)
 * ============================================================================
 * Placeholder so the firmware links. Member 5 replaces this with the real
 * LCD display implementation.
 * ============================================================================
 */

#include "display_task.h"

#include "FreeRTOS.h"
#include "task.h"
#include "rtos_objects.h"
#include "sm_types.h"
#include "config.h"

void display_task(void *params)
{
    (void)params;
    TickType_t last_wake = xTaskGetTickCount();
    display_msg_t msg;
    for (;;) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(DISPLAY_PERIOD_MS));
        RTOS_JOB_BEGIN();
        /* TODO (Member 5): take xI2cMutex, read xDisplayMailbox,
         * call lcd_update_line(0, msg.row0) / lcd_update_line(1, msg.row1). */
        if (xQueuePeek(xDisplayMailbox, &msg, 0) == pdPASS) {
            (void)msg;
        }
        RTOS_JOB_END(RTOS_TASK_DISPLAY);
    }
}
