#ifndef MS03_STATE_MACHINE_H
#define MS03_STATE_MACHINE_H

/*
 * ============================================================================
 * CONTRACT — PURE-C GAME STATE MACHINE (Owner: Member 4)
 * ============================================================================
 * Stub header so Member 7 (supervisor_task) can compile against the interface.
 * Member 4 implements sm_init() and sm_handle_event() in state_machine.c.
 *
 * This file has NO FreeRTOS headers — it uses only sm_types.h (Contract C).
 * The supervisor_task dispatches the actions returned in sm_actions_t.
 * ============================================================================
 */

#include <stdbool.h>
#include <stdint.h>
#include "sm_types.h"

#define SM_MAX_TX_LINES  4u

typedef enum {
    SM_TIMER_NONE    = 0,
    SM_TIMER_START   = 1,
    SM_TIMER_STOP    = 2
} sm_timer_action_t;

typedef struct {
    bool          has_motor_cmd;
    motor_cmd_t   motor_cmd;

    bool          has_feedback_cmd;
    feedback_cmd_t feedback_cmd;

    bool          has_display_msg;
    display_msg_t  display_msg;

    uint8_t       tx_count;
    tx_msg_t      tx_lines[SM_MAX_TX_LINES];

    sm_timer_action_t buzzer_timer;
    sm_timer_action_t desync_timer;
    sm_timer_action_t servo_timer;
} sm_actions_t;

void sm_init(void);

void sm_handle_event(const sys_event_t *ev, sm_actions_t *out);

#endif /* MS03_STATE_MACHINE_H */
