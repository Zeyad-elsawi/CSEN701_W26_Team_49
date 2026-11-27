/*
 * ============================================================================
 * supervisor_task.c — FreeRTOS GAME SUPERVISOR TASK (Owner: Member 7)
 * ============================================================================
 */

#include "supervisor_task.h"

#include "FreeRTOS.h"
#include "task.h"

#include "rtos_objects.h"
#include "sm_types.h"
#include "state_machine.h"
#include "config.h"

static void dispatch_timer(sm_timer_action_t action, rtos_timer_id_t id)
{
    switch (action) {
    case SM_TIMER_START:
        rtos_timer_start(id);
        break;
    case SM_TIMER_STOP:
        rtos_timer_stop(id);
        break;
    case SM_TIMER_NONE:
    default:
        break;
    }
}

static void dispatch_actions(const sm_actions_t *act)
{
    if (act->has_motor_cmd) {
        if (act->motor_cmd.type == MOTOR_CMD_STOP) {
            /* M6 fix: motor_task only reads xMotorQueue BETWEEN steps, so a
             * queued STOP alone would wait for the running step to finish
             * (up to STEP_FORWARD_MS). The abort bit stops it within
             * MOTOR_TICK_MS (web RESET, orb lost mid-step, reward start). */
            (void)xEventGroupSetBits(xSysEvents, BIT_MOTION_ABORT);
        }
        (void)xQueueSendToBack(xMotorQueue, &act->motor_cmd, pdMS_TO_TICKS(10));
    }

    if (act->has_feedback_cmd) {
        (void)xQueueSendToBack(xFeedbackQueue, &act->feedback_cmd, pdMS_TO_TICKS(10));
    }

    if (act->has_display_msg) {
        rtos_display_post(&act->display_msg);
    }

    for (uint8_t i = 0; i < act->tx_count && i < SM_MAX_TX_LINES; i++) {
        (void)xQueueSendToBack(xTxQueue, &act->tx_lines[i], pdMS_TO_TICKS(10));
    }

    dispatch_timer(act->buzzer_timer, RTOS_TIMER_BUZZER);
    dispatch_timer(act->desync_timer, RTOS_TIMER_DESYNC);
    dispatch_timer(act->servo_timer,  RTOS_TIMER_SERVO);
}

void supervisor_task(void *params)
{
    (void)params;

    sm_init();
    rtos_debug_printf("[supervisor] state machine initialised");

    sys_event_t ev;
    sm_actions_t actions;

    for (;;) {
        if (xQueueReceive(xEventQueue, &ev, pdMS_TO_TICKS(SUPERVISOR_TIMEOUT_MS)) == pdPASS) {
            RTOS_JOB_BEGIN();

            sm_handle_event(&ev, &actions);
            dispatch_actions(&actions);

            RTOS_JOB_END(RTOS_TASK_SUPERVISOR);
        }
    }
}
