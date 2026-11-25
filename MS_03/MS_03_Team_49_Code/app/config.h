#ifndef MS03_CONFIG_H
#define MS03_CONFIG_H

/*
 * ============================================================================
 * MS_03_Team_49 — CENTRAL PROJECT CONFIGURATION (Placeholders until calibrated)
 * ============================================================================
 * Locked decisions (see MS_03/context.md §0.5):
 *   - Transport: USB-serial to Laptop Flask web UI + OpenCV ArUco vision
 *   - Arrows:    Car-relative (track position + heading)
 *   - Reward:    Electromagnet OFF (drop plate) + Servo 90 deg for 2s + 1 step back
 *   - Reset:     Manual return to START; firmware resets state & re-arms solenoid
 *   - Board:     Assumed A3 sheet (420 x 297 mm landscape) until final board is chosen
 * ============================================================================
 */

/* --- Phase 1: 4-Digit Clue Code --- */
#define CLUE_CODE_STR           "4915"

/* --- A3 Paper Maze Geometry Placeholders (update once chassis & board are measured) --- */
#define MAZE_COLS               4u
#define MAZE_ROWS               2u
#define MAZE_CELL_MM            100u

#define MAZE_START_ROW          0u
#define MAZE_START_COL          0u
#define MAZE_START_HEADING      0u   /* 0=N (+row), 1=E (+col), 2=S (-row), 3=W (-col) */

#define MAZE_END_ROW            (MAZE_ROWS - 1u)
#define MAZE_END_COL            (MAZE_COLS - 1u)

/* --- Timing Constants (ms) --- */
#define BUZZER_WARNING_MS       3000u
#define DESYNC_PAUSE_MS         1000u
#define SERVO_REWARD_MS         2000u

/* --- Motion Calibration Placeholders (measure on physical car!) --- */
#define STEP_FORWARD_MS         600u
#define STEP_BACKWARD_MS        600u
#define PIVOT_90_DEG_MS         400u
#define DRIVE_SPEED_PWM         180u

/* --- FreeRTOS Task Priorities (Tutorial 7: larger number = higher priority) --- */
#define PRIO_MOTOR_TASK         6u
#define PRIO_SENSOR_TASK        5u
#define PRIO_COMM_TASK          4u
#define PRIO_SUPERVISOR_TASK    3u
#define PRIO_FEEDBACK_TASK      2u
#define PRIO_DISPLAY_TASK       1u

#endif /* MS03_CONFIG_H */
