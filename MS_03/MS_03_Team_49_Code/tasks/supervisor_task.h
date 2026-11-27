#ifndef MS03_SUPERVISOR_TASK_H
#define MS03_SUPERVISOR_TASK_H

/*
 * ============================================================================
 * supervisor_task — FreeRTOS GAME SUPERVISOR TASK (Owner: Member 7)
 * ============================================================================
 * Blocks on xEventQueue; calls sm_handle_event() (Member 4's pure-C state
 * machine) for every event and dispatches the returned sm_actions_t to:
 *   - xMotorQueue     (motor_cmd_t)
 *   - xFeedbackQueue  (feedback_cmd_t)
 *   - xDisplayMailbox (display_msg_t, xQueueOverwrite)
 *   - xTxQueue        (tx_msg_t protocol lines)
 *   - rtos_timer_start/stop (buzzer, desync, servo)
 *
 * Priority: PRIO_SUPERVISOR_TASK (3).
 * Stack:    STACK_SUPERVISOR_TASK (768 words).
 * ============================================================================
 */

void supervisor_task(void *params);

#endif /* MS03_SUPERVISOR_TASK_H */
