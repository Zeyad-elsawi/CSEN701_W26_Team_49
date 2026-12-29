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

/* --- Testing Override: Orb Always Active ---
 * Set to 1u to force the capacitive touch orb always ON (for testing).
 * Set to 0u to require holding the physical orb sensor (normal game mode).
 */
#ifndef ORB_ALWAYS_ON
#define ORB_ALWAYS_ON           0u
#endif
#ifndef UI_ORB_CONTROL
#define UI_ORB_CONTROL          1u   /* 1 = Web UI ON/OFF button controls orb (physical driver kept intact) */
#endif

/*
 * --- Physical Foam-Board Maze Geometry (3 rows x 2 cols, ~330 mm cells) ---
 * Coordinate convention (matches OpenCV image & HTML grid, portrait board):
 *   (row=0, col=0) = TOP-LEFT; row grows DOWN (0..MAZE_ROWS-1), col grows RIGHT (0..MAZE_COLS-1).
 *   Corner ArUco IDs (DICT_4X4_50): TL=4, TR=3, BR=1, BL=2.
 *   START = bottom-right (2, 1) (ID 1) facing WEST (3, looking left).
 *   END   = top-left     (0, 0) (ID 4, Reward zone).
 */
#define MAZE_COLS               2u
#define MAZE_ROWS               3u
#define MAZE_CELL_MM            330u

#define MAZE_START_ROW          2u
#define MAZE_START_COL          1u
#define MAZE_START_HEADING      3u   /* 0=NORTH (row-1), 1=EAST (col+1), 2=SOUTH (row+1), 3=WEST (col-1) */

#define MAZE_END_ROW            0u
#define MAZE_END_COL            0u

/*
 * --- Hardcoded Physical Foam Walls (bidirectional blocked cell borders) ---
 * Format: { r1, c1, r2, c2 } — car cannot cross between (r1,c1) and (r2,c2).
 *   Wall 1: (1,1) <-> (2,1)  horizontal foam wall above START (right column)
 *   Wall 2: (0,0) <-> (0,1)  vertical foam wall left of END/Reward (top row)
 * Outer edges (row < 0, row >= MAZE_ROWS, col < 0, col >= MAZE_COLS) are also blocked.
 */
#define MAZE_WALL_COUNT         2u
#define MAZE_WALLS_INIT         { { 1u, 1u, 2u, 1u }, { 0u, 0u, 0u, 1u } }

/* --- Timing Constants (ms) --- */
#define BUZZER_WARNING_MS       3000u
#define DESYNC_PAUSE_MS         1000u
#define SERVO_REWARD_MS         2000u
#define AUTO_RESET_PAUSE_MS     650u   /* full motor stop wait between each auto-reset step */

/* --- Motion Calibration (tuned for 2WD chassis + ~250 g Defender shell on foam board) --- */
#define STEP_FORWARD_MS         900u
#define STEP_BACKWARD_MS        900u
#define AUTO_REVERSE_BOOST_PCT  115u   /* +15% reverse duration on auto-return to overcome rear-caster drag */
#define PIVOT_LEFT_90_DEG_MS    950u   /* calibrated 90-deg Left turn */
#define PIVOT_RIGHT_90_DEG_MS   750u   /* calibrated 90-deg Right turn */
#define PIVOT_90_DEG_MS         PIVOT_RIGHT_90_DEG_MS
#define DRIVE_SPEED_PWM         255u
#define DRIVE_LEFT_PWM          195u   /* calibrated straight-line Left PWM */
#define DRIVE_RIGHT_PWM         215u   /* calibrated straight-line Right PWM */
#define PIVOT_SPEED_PWM         255u   /* true 100% torque to overcome added shell + caster drag */
#define NUDGE_SPEED_PWM         200u   /* reduced PWM for gentle ~15% slight-left / slight-right trim */
#define NUDGE_ROT_PCT           22u    /* ~22% of 90-deg pivot time (~15% physical angle after startup) */
#define NUDGE_MIN_MS            160u
#define NUDGE_MAX_MS            450u

/* --- Wi-Fi TCP Bridge (Pico 2 W <-> Laptop Flask/AI over Wi-Fi) ---
 * Exact iOS UTF-8 SSID bytes verified on hotspot (or override via -DWIFI_SSID=...).
 * USB-Serial (COM5) also remains active at the same time as a wired fallback.
 */
#ifndef WIFI_SSID
#define WIFI_SSID               "Zyad\xe2\x80\x99" "s iPhone"  /* exact iOS UTF-8 bytes */
#endif
#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD           "zzzzzzzz"
#endif
#ifndef WIFI_TCP_PORT
#define WIFI_TCP_PORT           4242u
#endif
#define WIFI_CONNECT_TIMEOUT_MS 15000u

/* --- FreeRTOS Task Priorities (Tutorial 7: larger number = higher priority) --- */
#define PRIO_MOTOR_TASK         6u
#define PRIO_SENSOR_TASK        5u
#define PRIO_COMM_TASK          4u
#define PRIO_SUPERVISOR_TASK    3u
#define PRIO_FEEDBACK_TASK      2u
#define PRIO_DISPLAY_TASK       1u

#endif /* MS03_CONFIG_H */
