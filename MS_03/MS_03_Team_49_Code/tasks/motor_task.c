/*
 * ============================================================================
 * motor_task.c — FreeRTOS MOTOR CONTROL TASK (Owner: Member 7)
 * ============================================================================
 */

#include "motor_task.h"

#include <string.h>

#include "FreeRTOS.h"
#include "task.h"
#include "event_groups.h"

#include "rtos_objects.h"
#include "sm_types.h"
#include "config.h"
#include "motor_driver.h"

static void execute_drive(const motor_cmd_t *cmd)
{
    switch (cmd->type) {
    case MOTOR_CMD_FWD_STEP:
        car_move_forward(cmd->speed);
        break;
    case MOTOR_CMD_BACK_STEP:
        car_move_backward(cmd->speed);
        break;
    case MOTOR_CMD_PIVOT_LEFT:
        car_turn_left(cmd->speed);
        break;
    case MOTOR_CMD_PIVOT_RIGHT:
        car_turn_right(cmd->speed);
        break;
    case MOTOR_CMD_PAUSE:
    case MOTOR_CMD_STOP:
    default:
        car_stop();
        break;
    }
}

void motor_task(void *params)
{
    (void)params;
    motor_cmd_t cmd;

    for (;;) {
        if (xQueueReceive(xMotorQueue, &cmd, portMAX_DELAY) != pdPASS) {
            continue;
        }

        if (cmd.type == MOTOR_CMD_STOP) {
            RTOS_JOB_BEGIN();
            car_stop();
            RTOS_JOB_END(RTOS_TASK_MOTOR);
            continue;
        }

        /* RM jobs (RTOS_JOB_*) are the short CPU bursts between the 10 ms
         * waits — start, each poll slice, finish — not the whole 600 ms step,
         * matching the p = MOTOR_TICK_MS model in tasks/RM_ANALYSIS.md. */
        {
            RTOS_JOB_BEGIN();
            /* M6 fix: an abort raised while the car was IDLE (hand lifted
             * between moves, limit hit, reset, STOP already applied) is stale.
             * Without this clear it would cancel the next step after 10 ms,
             * including the reward retreat, so the game could never be won. */
            (void)xEventGroupClearBits(xSysEvents, BIT_MOTION_ABORT);
            execute_drive(&cmd);
            RTOS_JOB_END(RTOS_TASK_MOTOR);
        }

        uint32_t elapsed_ms = 0;
        bool aborted = false;

        while (elapsed_ms < cmd.duration_ms && !aborted) {
            vTaskDelay(pdMS_TO_TICKS(MOTOR_TICK_MS));
            elapsed_ms += MOTOR_TICK_MS;

            RTOS_JOB_BEGIN();
            EventBits_t bits = xEventGroupGetBits(xSysEvents);
            if (bits & BIT_MOTION_ABORT) {
                car_stop();
                xEventGroupClearBits(xSysEvents, BIT_MOTION_ABORT);
                aborted = true;
            }
            RTOS_JOB_END(RTOS_TASK_MOTOR);
        }

        {
            RTOS_JOB_BEGIN();
            if (!aborted) {
                car_stop();
            }

            sys_event_t ev;
            memset(&ev, 0, sizeof(ev));
            ev.type = aborted ? EV_STEP_ABORTED : EV_STEP_FINISHED;
            ev.data.ran_ms = elapsed_ms;
            rtos_post_event(&ev, pdMS_TO_TICKS(50));

            while (uxQueueMessagesWaiting(xMotorQueue) > 0) {
                motor_cmd_t discard;
                (void)xQueueReceive(xMotorQueue, &discard, 0);
            }
            RTOS_JOB_END(RTOS_TASK_MOTOR);
        }
    }
}
