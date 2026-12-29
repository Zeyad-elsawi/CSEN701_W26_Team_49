#ifndef MS03_SM_TYPES_H
#define MS03_SM_TYPES_H

#include <stdbool.h>
#include <stdint.h>
#include "rgb_led_driver.h"

/*
 * ============================================================================
 * CONTRACT C — SHARED PICO INTERNAL TYPES (Member 4 <-> Members 5/6/7 <-> M1)
 * ============================================================================
 * Pure C types with NO FreeRTOS headers so app/state_machine.c can be built
 * and unit-tested standalone or wired directly into FreeRTOS queues/mailboxes.
 *
 * Owners:
 *   - Member 4:        consumes sys_event_t in app/state_machine.c, emits actions
 *   - Members 5, 6, 7: pass these structs through FreeRTOS queues in tasks/
 *   - Member 1:        populates sys_event_t from USB-serial in comms/protocol.c
 * ============================================================================
 */

#define SM_CODE_MAX_LEN      8u
#define SM_TX_LINE_MAX_LEN  64u

/*
 * Maze Grid Coordinate Convention (shared by C array, OpenCV warp, & HTML table):
 *   - Origin (row = 0, col = 0) is TOP-LEFT of the overhead maze view.
 *   - row increases DOWNWARD  (0 .. MAZE_ROWS - 1)
 *   - col increases RIGHTWARD (0 .. MAZE_COLS - 1)
 *
 * Car heading on the maze grid (arrows are car-relative; Decision L3):
 */
typedef enum {
    HEADING_NORTH = 0,   /* Up    on overhead view: row - 1 */
    HEADING_EAST  = 1,   /* Right on overhead view: col + 1 */
    HEADING_SOUTH = 2,   /* Down  on overhead view: row + 1 */
    HEADING_WEST  = 3    /* Left  on overhead view: col - 1 */
} car_heading_t;

/* Car-relative directional commands from the Web UI */
typedef enum {
    MOVE_DIR_NONE  = 0,
    MOVE_DIR_UP,           /* Forward 1 cell */
    MOVE_DIR_DOWN,         /* Backward 1 cell */
    MOVE_DIR_LEFT,         /* Pivot 90 deg left */
    MOVE_DIR_RIGHT,        /* Pivot 90 deg right */
    MOVE_DIR_SLIGHT_LEFT,  /* Low-PWM ~15% left micro-rotation (heading unchanged) */
    MOVE_DIR_SLIGHT_RIGHT  /* Low-PWM ~15% right micro-rotation (heading unchanged) */
} move_dir_t;

/* Top-level supervisor states (mirror MS_03_Team_49_Diagram.slx) */
typedef enum {
    SM_KEYPAD_LOCKED = 0,
    SM_READY,
    SM_MOVING_STEP,
    SM_WAIT_VISION,
    SM_DESYNC_PAUSE,
    SM_MARKER_LOST,
    SM_REWARD_SEQUENCE,
    SM_WON
} game_state_t;

/* Phase 3 vision verification outcomes */
typedef enum {
    VISION_SYNCED = 0,
    VISION_DESYNC,
    VISION_NOT_VISIBLE
} vision_status_t;

/* --- Input Events sent into xEventQueue -> supervisor_task --- */
typedef enum {
    EV_NONE = 0,
    /* From sensor_task (debounced edges) */
    EV_ORB_ON,
    EV_ORB_OFF,
    EV_LIMIT_HIT,
    EV_LIMIT_RELEASED,
    EV_RESET_PRESSED,
    /* From comm_task (parsed from Laptop USB-Serial) */
    EV_CMD_KEY,          /* uses data.code */
    EV_CMD_MOVE,         /* uses data.dir */
    EV_CMD_RESET,        /* Immediate reset (sync / emergency) */
    EV_CMD_AUTO_RESET,   /* Automatic return to START (only at reward end) */
    EV_CMD_AUTO_STEP,    /* Laptop closed-loop return step (dir + duration_ms, valid in SM_WON) */
    EV_CMD_PING,         /* Heartbeat check */
    EV_VISION_CELL,      /* uses data.cell (row, col) */
    EV_VISION_LOST,      /* ArUco marker not visible */
    /* From motor_task */
    EV_STEP_FINISHED,    /* Physical step or pivot completed */
    EV_STEP_ABORTED,     /* Aborted mid-step (orb lost / limit hit / reset) */
    /* From FreeRTOS software timers */
    EV_TIMER_DESYNC_DONE,
    EV_TIMER_SERVO_DONE,
    EV_TIMER_BUZZER_DONE
} sys_event_type_t;

typedef struct {
    uint8_t       row;
    uint8_t       col;
    bool          has_heading; /* true when camera ArUco ID 0 heading is included */
    car_heading_t heading;     /* 0=N, 1=E, 2=S, 3=W (valid iff has_heading) */
} maze_cell_t;

typedef struct {
    move_dir_t dir;
    uint16_t   duration_ms;
} auto_step_t;

typedef struct {
    sys_event_type_t type;
    union {
        char        code[SM_CODE_MAX_LEN]; /* EV_CMD_KEY */
        move_dir_t  dir;                   /* EV_CMD_MOVE */
        maze_cell_t cell;                  /* EV_VISION_CELL */
        auto_step_t auto_step;             /* EV_CMD_AUTO_STEP */
        uint32_t    ran_ms;                /* EV_STEP_FINISHED / EV_STEP_ABORTED */
    } data;
} sys_event_t;

/* --- Commands sent into xMotorQueue -> motor_task --- */
typedef enum {
    MOTOR_CMD_STOP = 0,
    MOTOR_CMD_FWD_STEP,
    MOTOR_CMD_BACK_STEP,
    MOTOR_CMD_PIVOT_LEFT,
    MOTOR_CMD_PIVOT_RIGHT,
    MOTOR_CMD_PAUSE
} motor_cmd_type_t;

typedef struct {
    motor_cmd_type_t type;
    uint16_t         speed;        /* 0..MOTOR_SPEED_MAX */
    uint32_t         duration_ms;  /* Calibrated step/pivot duration */
} motor_cmd_t;

/* --- Commands sent into xFeedbackQueue -> feedback_task --- */
typedef struct {
    bool        set_rgb;
    rgb_color_t rgb_color;

    bool        set_buzzer;
    bool        buzzer_on;         /* true = start tone, false = stop tone */

    bool        set_electromagnet;
    bool        electromagnet_hold;/* true = energized/hold, false = release/drop */

    bool        set_servo;
    uint8_t     servo_angle_deg;   /* 0..180 deg */
} feedback_cmd_t;

/* --- Latest-value mailbox (xDisplayMailbox) -> display_task --- */
typedef struct {
    char row0[17];                 /* Null-terminated 16-char LCD Row 0 */
    char row1[17];                 /* Null-terminated 16-char LCD Row 1 */
} display_msg_t;

/* --- Outgoing USB-Serial line (xTxQueue) -> comm_task --- */
typedef struct {
    char line[SM_TX_LINE_MAX_LEN]; /* Null-terminated ASCII line ending with '\n' */
} tx_msg_t;

#endif /* MS03_SM_TYPES_H */

