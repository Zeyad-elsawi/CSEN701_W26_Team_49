/*
 * ============================================================================
 * feedback_task.c — STUB (Owner: Member 5)
 * ============================================================================
 * Placeholder so the firmware links. Member 5 replaces this with the real
 * feedback actuator implementation (RGB, buzzer, electromagnet, servo).
 * ============================================================================
 */

#include "feedback_task.h"

#include "FreeRTOS.h"
#include "task.h"
#include "rtos_objects.h"
#include "sm_types.h"

void feedback_task(void *params)
{
    (void)params;
    feedback_cmd_t cmd;
    for (;;) {
        if (xQueueReceive(xFeedbackQueue, &cmd, portMAX_DELAY) == pdPASS) {
            RTOS_JOB_BEGIN();
            /* TODO (Member 5): apply cmd fields to RGB LED, buzzer,
             * electromagnet relay, and servo via HAL drivers. */
            (void)cmd;
            RTOS_JOB_END(RTOS_TASK_FEEDBACK);
        }
    }
}
