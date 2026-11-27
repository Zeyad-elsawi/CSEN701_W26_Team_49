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

        RTOS_JOB_BEGIN();

        if (cmd.type == MOTOR_CMD_STOP) {
            car_stop();
            RTOS_JOB_END(RTOS_TASK_MOTOR);
            continue;
        }

        execute_drive(&cmd);

        uint32_t elapsed_ms = 0;
        bool aborted = false;

        while (elapsed_ms < cmd.duration_ms) {
            vTaskDelay(pdMS_TO_TICKS(MOTOR_TICK_MS));
            elapsed_ms += MOTOR_TICK_MS;

            EventBits_t bits = xEventGroupGetBits(xSysEvents);
            if (bits & BIT_MOTION_ABORT) {
                car_stop();
                xEventGroupClearBits(xSysEvents, BIT_MOTION_ABORT);
                aborted = true;
                break;
            }
        }

        if (!aborted) {
            car_stop();
        }

        sys_event_t ev;
        memset(&ev, 0, sizeof(ev));
        ev.type = aborted ? EV_STEP_ABORTED : EV_STEP_FINISHED;
        rtos_post_event(&ev, pdMS_TO_TICKS(50));

        while (uxQueueMessagesWaiting(xMotorQueue) > 0) {
            motor_cmd_t discard;
            (void)xQueueReceive(xMotorQueue, &discard, 0);
        }

        RTOS_JOB_END(RTOS_TASK_MOTOR);
    }
}
