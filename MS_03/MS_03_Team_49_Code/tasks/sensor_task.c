/*
 * ============================================================================
 * sensor_task.c — STUB (Owner: Member 5)
 * ============================================================================
 * Placeholder so the firmware links. Member 5 replaces this with the real
 * sensor polling implementation (cap_touch, limit_switch, button).
 * ============================================================================
 */

#include "sensor_task.h"

#include "FreeRTOS.h"
#include "task.h"
#include "rtos_objects.h"
#include "config.h"

void sensor_task(void *params)
{
    (void)params;
    TickType_t last_wake = xTaskGetTickCount();
    for (;;) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SENSOR_PERIOD_MS));
        RTOS_JOB_BEGIN();
        /* TODO (Member 5): poll cap_touch_sample, limit_switch_sample,
         * button_sample; post edge events to xEventQueue; update xSysEvents
         * (BIT_ORB_ACTIVE, BIT_MOTION_ABORT). */
        RTOS_JOB_END(RTOS_TASK_SENSOR);
    }
}
