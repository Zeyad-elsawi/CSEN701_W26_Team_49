#include "state_machine.h"

#include "config.h"
#include "protocol.h"

#include <stdio.h>
#include <string.h>

/* All mutable game state is owned by the supervisor task. */
static game_state_t s_state;
static uint8_t s_row;
static uint8_t s_col;
static car_heading_t s_heading;
static bool s_orb_active;
static bool s_limit_hit;
static bool s_camera_at_end;
static bool s_auto_reset_active;
static bool s_auto_reset_pausing;
static uint8_t s_auto_reset_idx;
static uint8_t s_auto_reset_total;
static bool s_won_auto_step;
static bool s_nudge_step;
static bool s_reward_stepping_back;
static volatile uint32_t s_pivot_left_ms  = PIVOT_LEFT_90_DEG_MS;
static volatile uint32_t s_pivot_right_ms = PIVOT_RIGHT_90_DEG_MS;

/* Recorded player step stack for LIFO inverse auto-return to START:
 * Every executed player move pushes its exact inverse (Forward<->Reverse,
 * Left<->Right, SlightL<->SlightR) + actual motor run time in ms.
 * Phase 4's automatic 1-step-back deducts STEP_BACKWARD_MS from the top,
 * and AUTO_RESET pops & replays the remaining stack in reverse order.
 */
#define MAX_STEP_HISTORY 64u
#ifndef AUTO_REVERSE_BOOST_PCT
#define AUTO_REVERSE_BOOST_PCT 115u
#endif

typedef struct {
    move_dir_t inv_dir;
    uint32_t   ran_ms;
    uint32_t   cmd_ms;
} recorded_step_t;

static recorded_step_t s_history[MAX_STEP_HISTORY];
static uint8_t         s_history_len;
static bool            s_recording_step;
static move_dir_t      s_active_move_dir;
static uint32_t        s_active_cmd_ms;

/* A commanded move is committed only after the motor reports completion. */
static uint8_t s_pending_row;
static uint8_t s_pending_col;
static car_heading_t s_pending_heading;

static void clear_actions(sm_actions_t *out)
{
    memset(out, 0, sizeof(*out));
}

static void add_tx(sm_actions_t *out, const char *line)
{
    if (out->tx_count >= SM_MAX_TX_LINES || line == NULL) {
        return;
    }

    tx_msg_t *msg = &out->tx_lines[out->tx_count];
    size_t len = strlen(line);
    if (len >= sizeof(msg->line)) {
        len = sizeof(msg->line) - 1u;
    }
    memcpy(msg->line, line, len);
    msg->line[len] = '\0';
    out->tx_count++;
}

static void add_state(sm_actions_t *out)
{
    char line[SM_TX_LINE_MAX_LEN];
    (void)protocol_fmt_state(line, sizeof(line), s_state);
    add_tx(out, line);
}

static void add_position(sm_actions_t *out)
{
    char line[SM_TX_LINE_MAX_LEN];
    (void)protocol_fmt_pos(line, sizeof(line), s_row, s_col, s_heading);
    add_tx(out, line);
}

static void add_status(sm_actions_t *out, vision_status_t status)
{
    char line[SM_TX_LINE_MAX_LEN];
    (void)protocol_fmt_status(line, sizeof(line), status);
    add_tx(out, line);
}

static void set_motor(sm_actions_t *out, motor_cmd_type_t type,
                      uint32_t duration_ms)
{
    out->has_motor_cmd = true;
    out->motor_cmd.type = type;
    out->motor_cmd.speed = (type == MOTOR_CMD_STOP) ? 0u : DRIVE_SPEED_PWM;
    out->motor_cmd.duration_ms = duration_ms;
}

static void feedback_rgb(sm_actions_t *out, rgb_color_t color)
{
    out->has_feedback_cmd = true;
    out->feedback_cmd.set_rgb = true;
    out->feedback_cmd.rgb_color = color;
}

static void show_message(sm_actions_t *out, const char *row0, const char *row1)
{
    out->has_display_msg = true;
    (void)snprintf(out->display_msg.row0, sizeof(out->display_msg.row0), "%s", row0);
    (void)snprintf(out->display_msg.row1, sizeof(out->display_msg.row1), "%s", row1);
}

static bool cell_in_bounds(uint8_t row, uint8_t col)
{
    return row < MAZE_ROWS && col < MAZE_COLS;
}

static bool is_wall_between(uint8_t r1, uint8_t c1, uint8_t r2, uint8_t c2)
{
#if defined(MAZE_WALL_COUNT) && (MAZE_WALL_COUNT > 0u)
    static const uint8_t walls[MAZE_WALL_COUNT][4] = MAZE_WALLS_INIT;
    for (uint8_t i = 0u; i < MAZE_WALL_COUNT; i++) {
        if ((r1 == walls[i][0] && c1 == walls[i][1] &&
             r2 == walls[i][2] && c2 == walls[i][3]) ||
            (r1 == walls[i][2] && c1 == walls[i][3] &&
             r2 == walls[i][0] && c2 == walls[i][1])) {
            return true;
        }
    }
#else
    (void)r1;
    (void)c1;
    (void)r2;
    (void)c2;
#endif
    return false;
}

typedef enum {
    MOVE_OK = 0,
    MOVE_OUT_OF_BOUNDS,
    MOVE_WALL_BLOCKED
} move_check_t;

static bool tracked_at_end(void)
{
    return s_row == MAZE_END_ROW && s_col == MAZE_END_COL;
}

static void begin_reward(sm_actions_t *out)
{
    s_state = SM_REWARD_SEQUENCE;
    s_reward_stepping_back = false;
    set_motor(out, MOTOR_CMD_STOP, 0u);
    feedback_rgb(out, RGB_COLOR_BLUE);
    out->feedback_cmd.set_electromagnet = true;
    out->feedback_cmd.electromagnet_hold = false;
    out->feedback_cmd.set_servo = true;
    out->feedback_cmd.servo_angle_deg = 90u;
    out->servo_timer = SM_TIMER_START;
    show_message(out, "Maze complete", "Reward released");
    add_state(out);
}

static bool reward_condition_met(void)
{
    return s_limit_hit && s_camera_at_end && tracked_at_end();
}

static void maybe_begin_reward(sm_actions_t *out)
{
    if (s_state != SM_REWARD_SEQUENCE && s_state != SM_WON &&
        reward_condition_met()) {
        begin_reward(out);
    }
}

static uint32_t clamp_nudge_ms(uint32_t pivot_ms)
{
    uint32_t d = (pivot_ms * NUDGE_ROT_PCT) / 100u;
    if (d < NUDGE_MIN_MS) {
        d = NUDGE_MIN_MS;
    }
    if (d > NUDGE_MAX_MS) {
        d = NUDGE_MAX_MS;
    }
    return d;
}

static move_dir_t invert_move_dir(move_dir_t dir)
{
    switch (dir) {
    case MOVE_DIR_UP:           return MOVE_DIR_DOWN;
    case MOVE_DIR_DOWN:         return MOVE_DIR_UP;
    case MOVE_DIR_LEFT:         return MOVE_DIR_RIGHT;
    case MOVE_DIR_RIGHT:        return MOVE_DIR_LEFT;
    case MOVE_DIR_SLIGHT_LEFT:  return MOVE_DIR_SLIGHT_RIGHT;
    case MOVE_DIR_SLIGHT_RIGHT: return MOVE_DIR_SLIGHT_LEFT;
    default:                    return MOVE_DIR_NONE;
    }
}

static void record_completed_player_step(uint32_t ran_ms)
{
    if (!s_recording_step) {
        return;
    }
    s_recording_step = false;
    uint32_t actual = (ran_ms > 0u) ? ran_ms : s_active_cmd_ms;
    if (actual < 40u) {
        return;
    }
    move_dir_t inv = invert_move_dir(s_active_move_dir);
    if (inv == MOVE_DIR_NONE) {
        return;
    }
    if (s_history_len >= MAX_STEP_HISTORY) {
        memmove(&s_history[0], &s_history[1],
                (MAX_STEP_HISTORY - 1u) * sizeof(s_history[0]));
        s_history_len = (uint8_t)(MAX_STEP_HISTORY - 1u);
    }
    s_history[s_history_len].inv_dir = inv;
    s_history[s_history_len].ran_ms  = actual;
    s_history[s_history_len].cmd_ms  = (s_active_cmd_ms > 0u) ? s_active_cmd_ms : actual;
    s_history_len++;
}

static void consume_reward_step_back_from_history(void)
{
    if (s_recording_step) {
        record_completed_player_step(s_active_cmd_ms);
    }
    uint32_t credit_ms = STEP_BACKWARD_MS;
    while (credit_ms > 0u && s_history_len > 0u &&
           s_history[s_history_len - 1u].inv_dir == MOVE_DIR_DOWN) {
        uint32_t top_ms = s_history[s_history_len - 1u].ran_ms;
        if (top_ms <= credit_ms + 60u) {
            credit_ms = (top_ms < credit_ms) ? (credit_ms - top_ms) : 0u;
            s_history_len--;
        } else {
            uint32_t rem = top_ms - credit_ms;
            credit_ms = 0u;
            if (rem < 250u && s_history_len >= 2u &&
                s_history[s_history_len - 2u].inv_dir == MOVE_DIR_DOWN) {
                s_history[s_history_len - 2u].ran_ms += rem;
                s_history_len--;
            } else {
                s_history[s_history_len - 1u].ran_ms = rem;
            }
        }
    }
}

static void ensure_fallback_history_if_empty(void)
{
    if (s_history_len > 0u ||
        (s_row == MAZE_START_ROW && s_col == MAZE_START_COL)) {
        return;
    }
    /* Fallback from (1,0, North) -> (2,1, West): DOWN, LEFT, DOWN (bottom-to-top LIFO) */
    s_history[0].inv_dir = MOVE_DIR_DOWN;
    s_history[0].ran_ms  = STEP_FORWARD_MS;
    s_history[0].cmd_ms  = STEP_FORWARD_MS;
    s_history[1].inv_dir = MOVE_DIR_LEFT;
    s_history[1].ran_ms  = s_pivot_right_ms;
    s_history[1].cmd_ms  = s_pivot_right_ms;
    s_history[2].inv_dir = MOVE_DIR_DOWN;
    s_history[2].ran_ms  = STEP_FORWARD_MS;
    s_history[2].cmd_ms  = STEP_FORWARD_MS;
    s_history_len = 3u;
}

static move_check_t calculate_move(move_dir_t dir, motor_cmd_t *cmd,
                                   uint8_t *row, uint8_t *col,
                                   car_heading_t *heading)
{
    int next_row = (int)s_row;
    int next_col = (int)s_col;
    *row = s_row;
    *col = s_col;
    *heading = s_heading;
    cmd->speed = DRIVE_SPEED_PWM;

    switch (dir) {
    case MOVE_DIR_UP:
        cmd->type = MOTOR_CMD_FWD_STEP;
        cmd->duration_ms = STEP_FORWARD_MS;
        switch (s_heading) {
        case HEADING_NORTH: next_row--; break;
        case HEADING_EAST:  next_col++; break;
        case HEADING_SOUTH: next_row++; break;
        case HEADING_WEST:  next_col--; break;
        default: return MOVE_OUT_OF_BOUNDS;
        }
        break;
    case MOVE_DIR_DOWN:
        cmd->type = MOTOR_CMD_BACK_STEP;
        cmd->duration_ms = STEP_BACKWARD_MS;
        switch (s_heading) {
        case HEADING_NORTH: next_row++; break;
        case HEADING_EAST:  next_col--; break;
        case HEADING_SOUTH: next_row--; break;
        case HEADING_WEST:  next_col++; break;
        default: return MOVE_OUT_OF_BOUNDS;
        }
        break;
    case MOVE_DIR_LEFT:
        cmd->type = MOTOR_CMD_PIVOT_LEFT;
        cmd->speed = PIVOT_SPEED_PWM;
        cmd->duration_ms = s_pivot_left_ms;
        *heading = (car_heading_t)(((unsigned)s_heading + 3u) % 4u);
        break;
    case MOVE_DIR_RIGHT:
        cmd->type = MOTOR_CMD_PIVOT_RIGHT;
        cmd->speed = PIVOT_SPEED_PWM;
        cmd->duration_ms = s_pivot_right_ms;
        *heading = (car_heading_t)(((unsigned)s_heading + 1u) % 4u);
        break;
    case MOVE_DIR_SLIGHT_LEFT:
        cmd->type = MOTOR_CMD_PIVOT_LEFT;
        cmd->speed = NUDGE_SPEED_PWM;
        cmd->duration_ms = clamp_nudge_ms(s_pivot_left_ms);
        break;
    case MOVE_DIR_SLIGHT_RIGHT:
        cmd->type = MOTOR_CMD_PIVOT_RIGHT;
        cmd->speed = NUDGE_SPEED_PWM;
        cmd->duration_ms = clamp_nudge_ms(s_pivot_right_ms);
        break;
    default:
        return MOVE_OUT_OF_BOUNDS;
    }

    if (next_row < 0 || next_col < 0 ||
        next_row >= (int)MAZE_ROWS || next_col >= (int)MAZE_COLS) {
        /* Allow unlimited forward movement inside the END cell (0,0) ONLY
         * so the car can inch up to and press the physical limit switch. */
        if (dir == MOVE_DIR_UP && tracked_at_end()) {
            *row = s_row;
            *col = s_col;
            return MOVE_OK;
        }
        return MOVE_OUT_OF_BOUNDS;
    }

    if (is_wall_between(s_row, s_col, (uint8_t)next_row, (uint8_t)next_col)) {
        return MOVE_WALL_BLOCKED;
    }

    *row = (uint8_t)next_row;
    *col = (uint8_t)next_col;
    return MOVE_OK;
}

static void reset_game(sm_actions_t *out);

static void start_auto_reset_step(sm_actions_t *out)
{
    if (s_history_len == 0u) {
        s_auto_reset_active = false;
        s_auto_reset_pausing = false;
        reset_game(out);
        return;
    }
    s_history_len--;
    recorded_step_t step = s_history[s_history_len];
    s_auto_reset_idx++;

    motor_cmd_t cmd;
    uint8_t next_r = s_row;
    uint8_t next_c = s_col;
    car_heading_t next_h = s_heading;
    int r_i = (int)s_row;
    int c_i = (int)s_col;
    uint32_t base_cmd_ms = (step.cmd_ms > 0u) ? step.cmd_ms : step.ran_ms;

    switch (step.inv_dir) {
    case MOVE_DIR_UP:
        cmd.type = MOTOR_CMD_FWD_STEP;
        cmd.speed = DRIVE_SPEED_PWM;
        cmd.duration_ms = step.ran_ms;
        if (step.ran_ms >= 450u) {
            switch (s_heading) {
            case HEADING_NORTH: r_i--; break;
            case HEADING_EAST:  c_i++; break;
            case HEADING_SOUTH: r_i++; break;
            case HEADING_WEST:  c_i--; break;
            default: break;
            }
        }
        break;
    case MOVE_DIR_DOWN:
        cmd.type = MOTOR_CMD_BACK_STEP;
        cmd.speed = DRIVE_SPEED_PWM;
        cmd.duration_ms = (step.ran_ms * AUTO_REVERSE_BOOST_PCT) / 100u;
        if (step.ran_ms >= 450u) {
            switch (s_heading) {
            case HEADING_NORTH: r_i++; break;
            case HEADING_EAST:  c_i--; break;
            case HEADING_SOUTH: r_i--; break;
            case HEADING_WEST:  c_i++; break;
            default: break;
            }
        }
        break;
    case MOVE_DIR_LEFT:
        cmd.type = MOTOR_CMD_PIVOT_LEFT;
        cmd.speed = PIVOT_SPEED_PWM;
        cmd.duration_ms = (base_cmd_ms > 0u)
                        ? ((step.ran_ms * s_pivot_left_ms) / base_cmd_ms)
                        : s_pivot_left_ms;
        if (step.ran_ms * 2u >= base_cmd_ms) {
            next_h = (car_heading_t)(((unsigned)s_heading + 3u) % 4u);
        }
        break;
    case MOVE_DIR_RIGHT:
        cmd.type = MOTOR_CMD_PIVOT_RIGHT;
        cmd.speed = PIVOT_SPEED_PWM;
        cmd.duration_ms = (base_cmd_ms > 0u)
                        ? ((step.ran_ms * s_pivot_right_ms) / base_cmd_ms)
                        : s_pivot_right_ms;
        if (step.ran_ms * 2u >= base_cmd_ms) {
            next_h = (car_heading_t)(((unsigned)s_heading + 1u) % 4u);
        }
        break;
    case MOVE_DIR_SLIGHT_LEFT: {
        uint32_t target = clamp_nudge_ms(s_pivot_left_ms);
        cmd.type = MOTOR_CMD_PIVOT_LEFT;
        cmd.speed = NUDGE_SPEED_PWM;
        cmd.duration_ms = (base_cmd_ms > 0u)
                        ? ((step.ran_ms * target) / base_cmd_ms)
                        : target;
        break;
    }
    case MOVE_DIR_SLIGHT_RIGHT:
    default: {
        uint32_t target = clamp_nudge_ms(s_pivot_right_ms);
        cmd.type = MOTOR_CMD_PIVOT_RIGHT;
        cmd.speed = NUDGE_SPEED_PWM;
        cmd.duration_ms = (base_cmd_ms > 0u)
                        ? ((step.ran_ms * target) / base_cmd_ms)
                        : target;
        break;
    }
    }

    if (cmd.duration_ms < 80u) {
        cmd.duration_ms = 80u;
    }

    if (r_i >= 0 && r_i < (int)MAZE_ROWS && c_i >= 0 && c_i < (int)MAZE_COLS &&
        !is_wall_between(s_row, s_col, (uint8_t)r_i, (uint8_t)c_i)) {
        next_r = (uint8_t)r_i;
        next_c = (uint8_t)c_i;
    }

    s_pending_row = next_r;
    s_pending_col = next_c;
    s_pending_heading = next_h;
    s_state = SM_MOVING_STEP;
    out->has_motor_cmd = true;
    out->motor_cmd = cmd;
    {
        char r1[17];
        (void)snprintf(r1, sizeof(r1), "Step %u/%u",
                       (unsigned)s_auto_reset_idx,
                       (unsigned)s_auto_reset_total);
        show_message(out, "Auto-Resetting", r1);
    }
    add_state(out);
}

static void reset_game(sm_actions_t *out)
{
    s_state = SM_KEYPAD_LOCKED;
    s_row = MAZE_START_ROW;
    s_col = MAZE_START_COL;
    s_heading = (car_heading_t)MAZE_START_HEADING;
    s_pending_row = s_row;
    s_pending_col = s_col;
    s_pending_heading = s_heading;
    s_orb_active = (ORB_ALWAYS_ON != 0u);
    s_limit_hit = false;
    s_camera_at_end = false;
    s_auto_reset_active = false;
    s_auto_reset_pausing = false;
    s_auto_reset_idx = 0u;
    s_auto_reset_total = 0u;
    s_history_len = 0u;
    s_recording_step = false;
    s_active_move_dir = MOVE_DIR_NONE;
    s_active_cmd_ms = 0u;
    s_won_auto_step = false;
    s_nudge_step = false;
    s_reward_stepping_back = false;

    set_motor(out, MOTOR_CMD_STOP, 0u);
    out->has_feedback_cmd = true;
    out->feedback_cmd.set_rgb = true;
    out->feedback_cmd.rgb_color = s_orb_active ? RGB_COLOR_GREEN : RGB_COLOR_RED;
    out->feedback_cmd.set_buzzer = true;
    out->feedback_cmd.buzzer_on = false;
    out->feedback_cmd.set_electromagnet = true;
    out->feedback_cmd.electromagnet_hold = true;
    out->feedback_cmd.set_servo = true;
    out->feedback_cmd.servo_angle_deg = 0u;
    out->buzzer_timer = SM_TIMER_STOP;
    out->desync_timer = SM_TIMER_STOP;
    out->servo_timer = SM_TIMER_STOP;
    show_message(out, "Team 49 - MS_03", "Enter Code");
    {
        char line[SM_TX_LINE_MAX_LEN];
        (void)protocol_fmt_auth(line, sizeof(line), s_orb_active);
        add_tx(out, line);
    }
    add_state(out);
}

void sm_init(void)
{
    s_state = SM_KEYPAD_LOCKED;
    s_row = MAZE_START_ROW;
    s_col = MAZE_START_COL;
    s_heading = (car_heading_t)MAZE_START_HEADING;
    s_pending_row = s_row;
    s_pending_col = s_col;
    s_pending_heading = s_heading;
    s_orb_active = (ORB_ALWAYS_ON != 0u);
    s_limit_hit = false;
    s_camera_at_end = false;
    s_auto_reset_active = false;
    s_auto_reset_pausing = false;
    s_auto_reset_idx = 0u;
    s_auto_reset_total = 0u;
    s_history_len = 0u;
    s_recording_step = false;
    s_active_move_dir = MOVE_DIR_NONE;
    s_active_cmd_ms = 0u;
    s_won_auto_step = false;
    s_nudge_step = false;
    s_reward_stepping_back = false;
}

void sm_set_pivot_ms(uint32_t left_ms, uint32_t right_ms)
{
    if (left_ms >= 150u && left_ms <= 3000u) {
        s_pivot_left_ms = left_ms;
    }
    if (right_ms >= 150u && right_ms <= 3000u) {
        s_pivot_right_ms = right_ms;
    }
}

void sm_handle_event(const sys_event_t *ev, sm_actions_t *out)
{
    if (out == NULL) {
        return;
    }
    clear_actions(out);
    if (ev == NULL) {
        return;
    }

    if (ev->type == EV_CMD_PING) {
        char line[SM_TX_LINE_MAX_LEN];
        (void)protocol_fmt_pong(line, sizeof(line));
        add_tx(out, line);
        return;
    }

    if (ev->type == EV_CMD_RESET || ev->type == EV_RESET_PRESSED) {
        reset_game(out);
        return;
    }

    if (ev->type == EV_CMD_AUTO_RESET) {
        bool at_reward = (s_state == SM_WON);
        if (!at_reward || s_auto_reset_active) {
            char line[SM_TX_LINE_MAX_LEN];
            (void)protocol_fmt_err(line, sizeof(line), "NOT_AT_END");
            add_tx(out, line);
            return;
        }
        ensure_fallback_history_if_empty();
        if (s_history_len == 0u) {
            reset_game(out);
            return;
        }
        s_auto_reset_active = true;
        s_auto_reset_pausing = false;
        s_auto_reset_idx = 0u;
        s_auto_reset_total = s_history_len;
        start_auto_reset_step(out);
        return;
    }

    if (ev->type == EV_CMD_AUTO_STEP) {
        if (s_state != SM_WON || s_auto_reset_active || s_won_auto_step) {
            char line[SM_TX_LINE_MAX_LEN];
            (void)protocol_fmt_err(line, sizeof(line), "NOT_AT_END");
            add_tx(out, line);
            return;
        }
        motor_cmd_t cmd;
        uint8_t next_r = s_row;
        uint8_t next_c = s_col;
        car_heading_t next_h = s_heading;
        int r_i = (int)s_row;
        int c_i = (int)s_col;
        uint16_t dur = ev->data.auto_step.duration_ms;
        bool full_step = (dur >= 500u);

        switch (ev->data.auto_step.dir) {
        case MOVE_DIR_UP:
            cmd.type = MOTOR_CMD_FWD_STEP;
            cmd.speed = DRIVE_SPEED_PWM;
            cmd.duration_ms = dur;
            if (full_step) {
                switch (s_heading) {
                case HEADING_NORTH: r_i--; break;
                case HEADING_EAST:  c_i++; break;
                case HEADING_SOUTH: r_i++; break;
                case HEADING_WEST:  c_i--; break;
                default: break;
                }
            }
            break;
        case MOVE_DIR_DOWN:
            cmd.type = MOTOR_CMD_BACK_STEP;
            cmd.speed = DRIVE_SPEED_PWM;
            cmd.duration_ms = dur;
            if (full_step) {
                switch (s_heading) {
                case HEADING_NORTH: r_i++; break;
                case HEADING_EAST:  c_i--; break;
                case HEADING_SOUTH: r_i--; break;
                case HEADING_WEST:  c_i++; break;
                default: break;
                }
            }
            break;
        case MOVE_DIR_LEFT:
            cmd.type = MOTOR_CMD_PIVOT_LEFT;
            cmd.speed = PIVOT_SPEED_PWM;
            cmd.duration_ms = dur;
            if (full_step) {
                next_h = (car_heading_t)(((unsigned)s_heading + 3u) % 4u);
            }
            break;
        case MOVE_DIR_RIGHT:
        default:
            cmd.type = MOTOR_CMD_PIVOT_RIGHT;
            cmd.speed = PIVOT_SPEED_PWM;
            cmd.duration_ms = dur;
            if (full_step) {
                next_h = (car_heading_t)(((unsigned)s_heading + 1u) % 4u);
            }
            break;
        }

        if (r_i >= 0 && r_i < (int)MAZE_ROWS && c_i >= 0 && c_i < (int)MAZE_COLS &&
            !is_wall_between(s_row, s_col, (uint8_t)r_i, (uint8_t)c_i)) {
            next_r = (uint8_t)r_i;
            next_c = (uint8_t)c_i;
        }

        s_pending_row = next_r;
        s_pending_col = next_c;
        s_pending_heading = next_h;
        s_won_auto_step = true;
        s_state = SM_MOVING_STEP;
        out->has_motor_cmd = true;
        out->motor_cmd = cmd;
        show_message(out, "Auto-Returning", "Vision guided");
        add_state(out);
        return;
    }

    if (ev->type == EV_ORB_ON) {
        s_orb_active = true;
        if (s_state != SM_REWARD_SEQUENCE && s_state != SM_WON) {
            feedback_rgb(out, RGB_COLOR_GREEN);
        }
        out->has_feedback_cmd = true;
        out->feedback_cmd.set_buzzer = true;
        out->feedback_cmd.buzzer_on = false;
        out->buzzer_timer = SM_TIMER_STOP;
        {
            char line[SM_TX_LINE_MAX_LEN];
            (void)protocol_fmt_auth(line, sizeof(line), true);
            add_tx(out, line);
        }
        return;
    }

    if (ev->type == EV_ORB_OFF) {
#if ORB_ALWAYS_ON
        s_orb_active = true;
        {
            char line[SM_TX_LINE_MAX_LEN];
            (void)protocol_fmt_auth(line, sizeof(line), true);
            add_tx(out, line);
        }
        return;
#else
        s_orb_active = false;
        if (s_state != SM_REWARD_SEQUENCE && s_state != SM_WON &&
            !s_auto_reset_active && !s_won_auto_step) {
            feedback_rgb(out, RGB_COLOR_RED);
            out->has_feedback_cmd = true;
            out->feedback_cmd.set_buzzer = true;
            out->feedback_cmd.buzzer_on = true;
            out->buzzer_timer = SM_TIMER_START;
        }
        if (s_state == SM_MOVING_STEP && !s_auto_reset_active && !s_won_auto_step) {
            set_motor(out, MOTOR_CMD_STOP, 0u);
        }
        {
            char line[SM_TX_LINE_MAX_LEN];
            (void)protocol_fmt_auth(line, sizeof(line), false);
            add_tx(out, line);
        }
        return;
#endif
    }

    switch (s_state) {
    case SM_KEYPAD_LOCKED:
        if (ev->type == EV_CMD_KEY) {
            char line[SM_TX_LINE_MAX_LEN];
            if (strncmp(ev->data.code, CLUE_CODE_STR, SM_CODE_MAX_LEN) == 0) {
                s_state = SM_READY;
                (void)protocol_fmt_key_ok(line, sizeof(line));
                add_tx(out, line);
                (void)protocol_fmt_auth(line, sizeof(line), s_orb_active);
                add_tx(out, line);
                add_position(out);
                add_state(out);
                out->has_feedback_cmd = true;
                out->feedback_cmd.set_electromagnet = true;
                out->feedback_cmd.electromagnet_hold = true;
                show_message(out, "Unlocked!", "Move the car");
            } else {
                (void)protocol_fmt_code_invalid(line, sizeof(line));
                add_tx(out, line);
                show_message(out, "Code invalid", "Try again");
            }
        }
        break;

    case SM_READY:
        if (ev->type == EV_CMD_MOVE) {
            if (!s_orb_active) {
                char line[SM_TX_LINE_MAX_LEN];
                (void)protocol_fmt_auth_failed(line, sizeof(line));
                add_tx(out, line);
                show_message(out, "Authentication", "Touch the orb");
                break;
            }

            motor_cmd_t cmd;
            uint8_t row, col;
            car_heading_t heading;
            move_check_t chk = calculate_move(ev->data.dir, &cmd, &row, &col, &heading);
            if (chk != MOVE_OK) {
                char line[SM_TX_LINE_MAX_LEN];
                const char *err_tag = (chk == MOVE_WALL_BLOCKED) ? "WALL_BLOCKED" : "OUT_OF_BOUNDS";
                (void)protocol_fmt_err(line, sizeof(line), err_tag);
                add_tx(out, line);
                show_message(out,
                             (chk == MOVE_WALL_BLOCKED) ? "WALL BLOCKED!" : "EDGE BLOCKED!",
                             "Turn around");
                break;
            }

            s_pending_row = row;
            s_pending_col = col;
            s_pending_heading = heading;
            s_auto_reset_active = false;
            s_nudge_step = (ev->data.dir == MOVE_DIR_SLIGHT_LEFT ||
                            ev->data.dir == MOVE_DIR_SLIGHT_RIGHT);
            s_recording_step = true;
            s_active_move_dir = ev->data.dir;
            s_active_cmd_ms = cmd.duration_ms;
            s_state = SM_MOVING_STEP;
            out->has_motor_cmd = true;
            out->motor_cmd = cmd;
            add_state(out);
        } else if (ev->type == EV_LIMIT_HIT) {
            s_limit_hit = true;
            maybe_begin_reward(out);
        } else if (ev->type == EV_LIMIT_RELEASED) {
            s_limit_hit = false;
        } else if (ev->type == EV_VISION_CELL) {
            if (cell_in_bounds(ev->data.cell.row, ev->data.cell.col)) {
                s_camera_at_end = ev->data.cell.row == MAZE_END_ROW &&
                                  ev->data.cell.col == MAZE_END_COL;
                bool changed = false;
                if (s_row != ev->data.cell.row || s_col != ev->data.cell.col) {
                    s_row = ev->data.cell.row;
                    s_col = ev->data.cell.col;
                    changed = true;
                }
                if (ev->data.cell.has_heading &&
                    ev->data.cell.heading <= HEADING_WEST &&
                    s_heading != ev->data.cell.heading) {
                    s_heading = ev->data.cell.heading;
                    changed = true;
                }
                if (changed) {
                    add_position(out);
                }
                maybe_begin_reward(out);
            }
        } else if (ev->type == EV_VISION_LOST) {
            if (tracked_at_end() && s_camera_at_end) {
                /* Keep car driveable inside END cell even if roof marker inches past top corner marker */
                break;
            }
            s_camera_at_end = false;
            s_state = SM_MARKER_LOST;
            add_status(out, VISION_NOT_VISIBLE);
            add_state(out);
            show_message(out, "car NOT VISIBLE", "Camera searching");
        } else if (ev->type == EV_TIMER_BUZZER_DONE) {
            out->has_feedback_cmd = true;
            out->feedback_cmd.set_buzzer = true;
            out->feedback_cmd.buzzer_on = false;
        }
        break;

    case SM_MOVING_STEP:
        if (ev->type == EV_LIMIT_HIT) {
            s_limit_hit = true;
            maybe_begin_reward(out);
        } else if (ev->type == EV_LIMIT_RELEASED) {
            s_limit_hit = false;
        } else if (ev->type == EV_STEP_FINISHED) {
            if (s_recording_step) {
                record_completed_player_step(ev->data.ran_ms);
            }
            if (s_auto_reset_active && s_auto_reset_pausing) {
                s_auto_reset_pausing = false;
                start_auto_reset_step(out);
            } else {
                s_row = s_pending_row;
                s_col = s_pending_col;
                s_heading = s_pending_heading;
                add_position(out);
                if (s_nudge_step) {
                    s_nudge_step = false;
                    s_state = SM_READY;
                    add_state(out);
                } else if (s_won_auto_step) {
                    s_won_auto_step = false;
                    s_state = SM_WON;
                    {
                        char line[SM_TX_LINE_MAX_LEN];
                        (void)protocol_fmt_step_done(line, sizeof(line));
                        add_tx(out, line);
                    }
                    add_state(out);
                } else if (s_auto_reset_active) {
                    if (s_history_len > 0u) {
                        /* Wait with motors stopped before starting the next inverse step */
                        s_auto_reset_pausing = true;
                        out->has_motor_cmd = true;
                        out->motor_cmd.type = MOTOR_CMD_PAUSE;
                        out->motor_cmd.speed = 0u;
                        out->motor_cmd.duration_ms = AUTO_RESET_PAUSE_MS;
                        show_message(out, "Auto-Resetting", "Waiting...");
                    } else {
                        s_auto_reset_active = false;
                        s_auto_reset_pausing = false;
                        reset_game(out);
                    }
                } else {
                    s_state = SM_WAIT_VISION;
                    {
                        char line[SM_TX_LINE_MAX_LEN];
                        (void)protocol_fmt_step_done(line, sizeof(line));
                        add_tx(out, line);
                    }
                    add_state(out);
                }
            }
        } else if (ev->type == EV_STEP_ABORTED) {
            if (s_recording_step) {
                record_completed_player_step(ev->data.ran_ms);
            }
            if (s_nudge_step) {
                s_nudge_step = false;
                s_state = SM_READY;
            } else if (s_won_auto_step) {
                s_won_auto_step = false;
                s_row = s_pending_row;
                s_col = s_pending_col;
                s_heading = s_pending_heading;
                add_position(out);
                s_state = SM_WON;
                {
                    char line[SM_TX_LINE_MAX_LEN];
                    (void)protocol_fmt_step_done(line, sizeof(line));
                    add_tx(out, line);
                }
            } else if (s_auto_reset_active) {
                s_auto_reset_active = false;
                s_auto_reset_pausing = false;
                s_state = SM_WON;
                set_motor(out, MOTOR_CMD_STOP, 0u);
                {
                    char line[SM_TX_LINE_MAX_LEN];
                    (void)protocol_fmt_err(line, sizeof(line), "RESET_ABORTED");
                    add_tx(out, line);
                }
                show_message(out, "Reset aborted", "Try again");
            } else {
                s_state = SM_WAIT_VISION;
                {
                    char line[SM_TX_LINE_MAX_LEN];
                    (void)protocol_fmt_step_done(line, sizeof(line));
                    add_tx(out, line);
                }
            }
            add_state(out);
        }
        break;

    case SM_WAIT_VISION:
    case SM_MARKER_LOST:
        if (ev->type == EV_LIMIT_HIT) {
            s_limit_hit = true;
        } else if (ev->type == EV_LIMIT_RELEASED) {
            s_limit_hit = false;
        }
        if (ev->type == EV_VISION_LOST) {
            if (tracked_at_end() && s_camera_at_end) {
                s_state = SM_READY;
                add_status(out, VISION_SYNCED);
                add_state(out);
                show_message(out, "At Finish Cell", "Drive to limit");
                maybe_begin_reward(out);
                break;
            }
            s_camera_at_end = false;
            s_state = SM_MARKER_LOST;
            add_status(out, VISION_NOT_VISIBLE);
            add_state(out);
            show_message(out, "car NOT VISIBLE", "Camera searching");
        } else if (ev->type == EV_VISION_CELL &&
                   cell_in_bounds(ev->data.cell.row, ev->data.cell.col)) {
            uint8_t camera_row = ev->data.cell.row;
            uint8_t camera_col = ev->data.cell.col;
            bool synced = camera_row == s_row && camera_col == s_col;
            bool heading_updated = false;
            s_camera_at_end = camera_row == MAZE_END_ROW && camera_col == MAZE_END_COL;

            if (ev->data.cell.has_heading &&
                ev->data.cell.heading <= HEADING_WEST &&
                s_heading != ev->data.cell.heading) {
                s_heading = ev->data.cell.heading;
                heading_updated = true;
            }

            if (!synced) {
                s_row = camera_row;
                s_col = camera_col;
                add_position(out);
                s_state = SM_DESYNC_PAUSE;
                out->desync_timer = SM_TIMER_START;
                add_status(out, VISION_DESYNC);
                show_message(out, "DESYNC DETECTED", "Pausing 1 second");
            } else {
                if (heading_updated) {
                    add_position(out);
                }
                s_state = SM_READY;
                add_status(out, VISION_SYNCED);
                show_message(out, "SYNCED", "Ready to move");
            }
            add_state(out);
            maybe_begin_reward(out);
        } else {
            maybe_begin_reward(out);
        }
        break;

    case SM_DESYNC_PAUSE:
        if (ev->type == EV_LIMIT_HIT) {
            s_limit_hit = true;
        } else if (ev->type == EV_LIMIT_RELEASED) {
            s_limit_hit = false;
        } else if (ev->type == EV_VISION_LOST) {
            s_camera_at_end = false;
            s_state = SM_MARKER_LOST;
            out->desync_timer = SM_TIMER_STOP;
            add_status(out, VISION_NOT_VISIBLE);
            add_state(out);
            show_message(out, "car NOT VISIBLE", "Camera searching");
        } else if (ev->type == EV_VISION_CELL &&
                   cell_in_bounds(ev->data.cell.row, ev->data.cell.col)) {
            s_camera_at_end = ev->data.cell.row == MAZE_END_ROW &&
                              ev->data.cell.col == MAZE_END_COL;
            if (ev->data.cell.has_heading &&
                ev->data.cell.heading <= HEADING_WEST &&
                s_heading != ev->data.cell.heading) {
                s_heading = ev->data.cell.heading;
                add_position(out);
            }
        } else if (ev->type == EV_TIMER_DESYNC_DONE) {
            s_state = SM_READY;
            add_state(out);
        }
        maybe_begin_reward(out);
        break;

    case SM_REWARD_SEQUENCE:
        if ((ev->type == EV_STEP_FINISHED || ev->type == EV_STEP_ABORTED) &&
            !s_reward_stepping_back && s_recording_step) {
            record_completed_player_step(ev->data.ran_ms);
        } else if (ev->type == EV_TIMER_SERVO_DONE && !s_reward_stepping_back) {
            int rr = (int)s_row;
            int rc = (int)s_col;
            consume_reward_step_back_from_history();
            out->servo_timer = SM_TIMER_STOP;
            out->has_feedback_cmd = true;
            out->feedback_cmd.set_servo = true;
            out->feedback_cmd.servo_angle_deg = 0u;
            /* Official Spec Phase 4: execute 1 step back to reveal dropped plate */
            switch (s_heading) {
            case HEADING_NORTH: rr++; break;
            case HEADING_EAST:  rc--; break;
            case HEADING_SOUTH: rr--; break;
            case HEADING_WEST:  rc++; break;
            default: break;
            }
            if (rr >= 0 && rr < (int)MAZE_ROWS && rc >= 0 && rc < (int)MAZE_COLS &&
                !is_wall_between(s_row, s_col, (uint8_t)rr, (uint8_t)rc)) {
                s_pending_row = (uint8_t)rr;
                s_pending_col = (uint8_t)rc;
            } else {
                s_pending_row = s_row;
                s_pending_col = s_col;
            }
            s_pending_heading = s_heading;
            s_reward_stepping_back = true;
            set_motor(out, MOTOR_CMD_BACK_STEP, STEP_BACKWARD_MS);
            show_message(out, "Reward dropped", "1 step back...");
        } else if ((ev->type == EV_STEP_FINISHED || ev->type == EV_STEP_ABORTED) &&
                   s_reward_stepping_back) {
            s_reward_stepping_back = false;
            s_row = s_pending_row;
            s_col = s_pending_col;
            s_heading = s_pending_heading;
            add_position(out);
            s_state = SM_WON;
            {
                char line[SM_TX_LINE_MAX_LEN];
                (void)protocol_fmt_win(line, sizeof(line));
                add_tx(out, line);
            }
            show_message(out, "You have won!", "Press Auto-Reset");
            add_state(out);
        }
        break;

    case SM_WON:
        if (ev->type == EV_LIMIT_RELEASED) {
            s_limit_hit = false;
        } else if (ev->type == EV_LIMIT_HIT) {
            s_limit_hit = true;
        } else if (ev->type == EV_VISION_CELL &&
                   cell_in_bounds(ev->data.cell.row, ev->data.cell.col)) {
            bool changed = false;
            if (s_row != ev->data.cell.row || s_col != ev->data.cell.col) {
                s_row = ev->data.cell.row;
                s_col = ev->data.cell.col;
                changed = true;
            }
            if (ev->data.cell.has_heading &&
                ev->data.cell.heading <= HEADING_WEST &&
                s_heading != ev->data.cell.heading) {
                s_heading = ev->data.cell.heading;
                changed = true;
            }
            if (changed) {
                add_position(out);
            }
        }
        break;
    }

    if (ev->type == EV_TIMER_BUZZER_DONE &&
        s_state != SM_REWARD_SEQUENCE && s_state != SM_WON) {
        out->has_feedback_cmd = true;
        out->feedback_cmd.set_buzzer = true;
        out->feedback_cmd.buzzer_on = false;
    }
}
