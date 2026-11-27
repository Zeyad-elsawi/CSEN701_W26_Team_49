/*
 * ============================================================================
 * state_machine.c — PURE-C GAME STATE MACHINE (Owner: Member 4)
 * ============================================================================
 * STUB: Member 4 replaces this with the full Phase 1-4 + Reset implementation.
 * This minimal stub lets the firmware compile and respond to basic events
 * (PING -> PONG, KEY -> ok/err, RESET) while the real logic is being built.
 * ============================================================================
 */

#include "state_machine.h"
#include "config.h"
#include "protocol.h"

#include <string.h>

static game_state_t s_state;
static uint8_t      s_row;
static uint8_t      s_col;
static uint8_t      s_heading;
static bool         s_orb_active;

static void actions_clear(sm_actions_t *out)
{
    memset(out, 0, sizeof(*out));
}

static void enqueue_tx(sm_actions_t *out, const char *line)
{
    if (out->tx_count < SM_MAX_TX_LINES) {
        size_t len = strlen(line);
        if (len >= SM_TX_LINE_MAX_LEN) {
            len = SM_TX_LINE_MAX_LEN - 1u;
        }
        memcpy(out->tx_lines[out->tx_count].line, line, len);
        out->tx_lines[out->tx_count].line[len] = '\0';
        out->tx_count++;
    }
}

void sm_init(void)
{
    s_state      = SM_KEYPAD_LOCKED;
    s_row        = MAZE_START_ROW;
    s_col        = MAZE_START_COL;
    s_heading    = MAZE_START_HEADING;
    s_orb_active = false;
}

void sm_handle_event(const sys_event_t *ev, sm_actions_t *out)
{
    actions_clear(out);
    if (ev == NULL) {
        return;
    }

    char buf[SM_TX_LINE_MAX_LEN];

    if (ev->type == EV_CMD_PING) {
        protocol_fmt_pong(buf, sizeof buf);
        enqueue_tx(out, buf);
        return;
    }

    if (ev->type == EV_CMD_RESET || ev->type == EV_RESET_PRESSED) {
        s_state   = SM_KEYPAD_LOCKED;
        s_row     = MAZE_START_ROW;
        s_col     = MAZE_START_COL;
        s_heading = MAZE_START_HEADING;
        s_orb_active = false;

        out->has_motor_cmd = true;
        out->motor_cmd.type = MOTOR_CMD_STOP;

        out->has_feedback_cmd = true;
        out->feedback_cmd.set_rgb = true;
        out->feedback_cmd.rgb_color = RGB_COLOR_RED;
        out->feedback_cmd.set_electromagnet = true;
        out->feedback_cmd.electromagnet_hold = true;
        out->feedback_cmd.set_servo = true;
        out->feedback_cmd.servo_angle_deg = 0;
        out->feedback_cmd.set_buzzer = true;
        out->feedback_cmd.buzzer_on = false;

        out->buzzer_timer = SM_TIMER_STOP;
        out->desync_timer = SM_TIMER_STOP;
        out->servo_timer  = SM_TIMER_STOP;

        out->has_display_msg = true;
        snprintf(out->display_msg.row0, sizeof out->display_msg.row0, "Team 49 - MS_03");
        snprintf(out->display_msg.row1, sizeof out->display_msg.row1, "Enter Code");

        protocol_fmt_state(buf, sizeof buf, s_state);
        enqueue_tx(out, buf);
        return;
    }

    switch (s_state) {
    case SM_KEYPAD_LOCKED:
        if (ev->type == EV_CMD_KEY) {
            if (strcmp(ev->data.code, CLUE_CODE_STR) == 0) {
                s_state = SM_READY;
                protocol_fmt_key_ok(buf, sizeof buf);
                enqueue_tx(out, buf);
                protocol_fmt_pos(buf, sizeof buf, s_row, s_col, (car_heading_t)s_heading);
                enqueue_tx(out, buf);
                protocol_fmt_state(buf, sizeof buf, s_state);
                enqueue_tx(out, buf);

                out->has_display_msg = true;
                snprintf(out->display_msg.row0, sizeof out->display_msg.row0, "Unlocked!");
                snprintf(out->display_msg.row1, sizeof out->display_msg.row1, "Move the car");

                out->has_feedback_cmd = true;
                out->feedback_cmd.set_electromagnet = true;
                out->feedback_cmd.electromagnet_hold = true;
            } else {
                protocol_fmt_code_invalid(buf, sizeof buf);
                enqueue_tx(out, buf);
            }
        }
        break;

    case SM_READY:
        if (ev->type == EV_ORB_ON) {
            s_orb_active = true;
            out->has_feedback_cmd = true;
            out->feedback_cmd.set_rgb = true;
            out->feedback_cmd.rgb_color = RGB_COLOR_GREEN;
            protocol_fmt_auth(buf, sizeof buf, true);
            enqueue_tx(out, buf);
        } else if (ev->type == EV_ORB_OFF) {
            s_orb_active = false;
            out->has_feedback_cmd = true;
            out->feedback_cmd.set_rgb = true;
            out->feedback_cmd.rgb_color = RGB_COLOR_RED;
            out->feedback_cmd.set_buzzer = true;
            out->feedback_cmd.buzzer_on = true;
            out->buzzer_timer = SM_TIMER_START;
            protocol_fmt_auth(buf, sizeof buf, false);
            enqueue_tx(out, buf);
        } else if (ev->type == EV_CMD_MOVE) {
            if (!s_orb_active) {
                protocol_fmt_auth_failed(buf, sizeof buf);
                enqueue_tx(out, buf);
            } else {
                s_state = SM_MOVING_STEP;
                out->has_motor_cmd = true;
                out->motor_cmd.speed = DRIVE_SPEED_PWM;
                switch (ev->data.dir) {
                case MOVE_DIR_UP:
                    out->motor_cmd.type = MOTOR_CMD_FWD_STEP;
                    out->motor_cmd.duration_ms = STEP_FORWARD_MS;
                    break;
                case MOVE_DIR_DOWN:
                    out->motor_cmd.type = MOTOR_CMD_BACK_STEP;
                    out->motor_cmd.duration_ms = STEP_BACKWARD_MS;
                    break;
                case MOVE_DIR_LEFT:
                    out->motor_cmd.type = MOTOR_CMD_PIVOT_LEFT;
                    out->motor_cmd.duration_ms = PIVOT_90_DEG_MS;
                    break;
                case MOVE_DIR_RIGHT:
                    out->motor_cmd.type = MOTOR_CMD_PIVOT_RIGHT;
                    out->motor_cmd.duration_ms = PIVOT_90_DEG_MS;
                    break;
                default:
                    s_state = SM_READY;
                    out->has_motor_cmd = false;
                    break;
                }
                protocol_fmt_state(buf, sizeof buf, s_state);
                enqueue_tx(out, buf);
            }
        } else if (ev->type == EV_TIMER_BUZZER_DONE) {
            out->has_feedback_cmd = true;
            out->feedback_cmd.set_buzzer = true;
            out->feedback_cmd.buzzer_on = false;
        }
        break;

    case SM_MOVING_STEP:
        if (ev->type == EV_ORB_OFF) {
            s_orb_active = false;
            out->has_motor_cmd = true;
            out->motor_cmd.type = MOTOR_CMD_STOP;
            out->has_feedback_cmd = true;
            out->feedback_cmd.set_rgb = true;
            out->feedback_cmd.rgb_color = RGB_COLOR_RED;
            out->feedback_cmd.set_buzzer = true;
            out->feedback_cmd.buzzer_on = true;
            out->buzzer_timer = SM_TIMER_START;
            protocol_fmt_auth(buf, sizeof buf, false);
            enqueue_tx(out, buf);
        } else if (ev->type == EV_STEP_FINISHED) {
            s_state = SM_WAIT_VISION;
            protocol_fmt_step_done(buf, sizeof buf);
            enqueue_tx(out, buf);
            protocol_fmt_state(buf, sizeof buf, s_state);
            enqueue_tx(out, buf);
        } else if (ev->type == EV_STEP_ABORTED) {
            s_state = SM_READY;
            protocol_fmt_state(buf, sizeof buf, s_state);
            enqueue_tx(out, buf);
        } else if (ev->type == EV_TIMER_BUZZER_DONE) {
            out->has_feedback_cmd = true;
            out->feedback_cmd.set_buzzer = true;
            out->feedback_cmd.buzzer_on = false;
        }
        break;

    case SM_WAIT_VISION:
        if (ev->type == EV_VISION_CELL) {
            if (ev->data.cell.row == s_row && ev->data.cell.col == s_col) {
                s_state = SM_READY;
                protocol_fmt_status(buf, sizeof buf, VISION_SYNCED);
                enqueue_tx(out, buf);
            } else {
                s_state = SM_DESYNC_PAUSE;
                s_row = ev->data.cell.row;
                s_col = ev->data.cell.col;
                protocol_fmt_pos(buf, sizeof buf, s_row, s_col, (car_heading_t)s_heading);
                enqueue_tx(out, buf);
                protocol_fmt_status(buf, sizeof buf, VISION_DESYNC);
                enqueue_tx(out, buf);
                out->desync_timer = SM_TIMER_START;
            }
            if (ev->data.cell.row == MAZE_END_ROW && ev->data.cell.col == MAZE_END_COL) {
                /* TODO: Member 4 — check limit_hit too for full reward logic */
            }
            protocol_fmt_state(buf, sizeof buf, s_state);
            enqueue_tx(out, buf);
        } else if (ev->type == EV_VISION_LOST) {
            s_state = SM_MARKER_LOST;
            protocol_fmt_status(buf, sizeof buf, VISION_NOT_VISIBLE);
            enqueue_tx(out, buf);
            protocol_fmt_state(buf, sizeof buf, s_state);
            enqueue_tx(out, buf);
        }
        break;

    case SM_DESYNC_PAUSE:
        if (ev->type == EV_TIMER_DESYNC_DONE) {
            s_state = SM_READY;
            protocol_fmt_state(buf, sizeof buf, s_state);
            enqueue_tx(out, buf);
        }
        break;

    case SM_MARKER_LOST:
        if (ev->type == EV_VISION_CELL) {
            s_state = SM_READY;
            s_row = ev->data.cell.row;
            s_col = ev->data.cell.col;
            protocol_fmt_pos(buf, sizeof buf, s_row, s_col, (car_heading_t)s_heading);
            enqueue_tx(out, buf);
            protocol_fmt_status(buf, sizeof buf, VISION_SYNCED);
            enqueue_tx(out, buf);
            protocol_fmt_state(buf, sizeof buf, s_state);
            enqueue_tx(out, buf);
        }
        break;

    case SM_REWARD_SEQUENCE:
    case SM_WON:
        /* TODO: Member 4 — full reward sequence + WIN state */
        break;
    }
}
