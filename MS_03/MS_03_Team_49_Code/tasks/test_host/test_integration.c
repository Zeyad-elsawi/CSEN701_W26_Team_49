/*
 * WHOLE-FIRMWARE INTEGRATION TEST (Member 6) — runs on the PC.
 *
 * Real code under test, on the real FreeRTOS kernel (Windows simulator port):
 *   rtos_objects.c, motor_task.c, sensor_task.c, supervisor_task.c,
 *   feedback_task.c, display_task.c, app/state_machine.c, comms/protocol.c
 * Faked: only the HAL drivers (this file). comm_task is replaced by the test
 * itself, which plays the LAPTOP (posts KEY/MOVE/CELL/RESET events, reads the
 * Pico's reply lines from xTxQueue) and the PLAYER (orb, limit switch).
 *
 *   powershell -File tasks/test_host/run_test_integration.ps1
 * Exit code 0 = all checks passed.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "rtos_objects.h"
#include "config.h"

#include "motor_task.h"
#include "sensor_task.h"
#include "supervisor_task.h"
#include "feedback_task.h"
#include "display_task.h"

#include "motor_driver.h"
#include "cap_touch_sensor.h"
#include "limit_switch.h"
#include "button_driver.h"
#include "rgb_led_driver.h"
#include "buzzer_driver.h"
#include "electromagnet_driver.h"
#include "servo_driver.h"
#include "lcd_driver.h"

static int s_failures;
static int s_checks;

#define CHECK(cond, msg)                                                   \
    do {                                                                   \
        s_checks++;                                                        \
        if (cond) { printf("  PASS  %s\n", msg); }                         \
        else      { printf("  FAIL  %s  (%s:%d)\n", msg, __FILE__, __LINE__); s_failures++; } \
        fflush(stdout);                                                    \
    } while (0)

uint32_t rtos_host_time_us(void)
{
    static LARGE_INTEGER freq;
    LARGE_INTEGER now;
    if (freq.QuadPart == 0) {
        QueryPerformanceFrequency(&freq);
    }
    QueryPerformanceCounter(&now);
    return (uint32_t) ((now.QuadPart * 1000000LL) / freq.QuadPart);
}

/* ======================= fake motor driver ======================= */
static volatile TickType_t s_drive_start;    /* tick of last car_move/turn */
static volatile TickType_t s_drive_stop;     /* tick of first car_stop after it */
static volatile bool       s_driving;
static volatile int        s_drive_count;

static void drive_begin(void)
{
    s_drive_start = xTaskGetTickCount();
    s_driving = true;
    s_drive_count++;
}
void car_move_forward(uint16_t speed)  { (void) speed; drive_begin(); }
void car_move_backward(uint16_t speed) { (void) speed; drive_begin(); }
void car_turn_left(uint16_t speed)     { (void) speed; drive_begin(); }
void car_turn_right(uint16_t speed)    { (void) speed; drive_begin(); }
void car_stop(void)
{
    if (s_driving) {
        s_drive_stop = xTaskGetTickCount();
        s_driving = false;
    }
}
static TickType_t last_drive_ms(void) { return s_drive_stop - s_drive_start; }

/* ======================= fake sensors ======================= */
static volatile bool s_orb_stable;
static volatile int  s_orb_next, s_limit_next, s_button_next;

cap_touch_event_t cap_touch_sample(uint pin)
{
    (void) pin;
    int e = s_orb_next;
    s_orb_next = CAP_TOUCH_EVENT_NONE;
    if (e == CAP_TOUCH_EVENT_ACTIVATED) s_orb_stable = true;
    if (e == CAP_TOUCH_EVENT_RELEASED)  s_orb_stable = false;
    return (cap_touch_event_t) e;
}
bool cap_touch_get_stable(void) { return s_orb_stable; }
limit_switch_event_t limit_switch_sample(uint pin)
{
    (void) pin;
    int e = s_limit_next;
    s_limit_next = LIMIT_SWITCH_EVENT_NONE;
    return (limit_switch_event_t) e;
}
button_event_t button_sample(uint pin)
{
    (void) pin;
    int e = s_button_next;
    s_button_next = BUTTON_EVENT_NONE;
    return (button_event_t) e;
}

/* ======================= fake actuators / LCD ======================= */
static volatile int s_magnet = -1, s_servo = -1, s_buzzer = -1, s_rgb = -1;
void electromagnet_hold(uint pin)    { (void) pin; s_magnet = 1; }
void electromagnet_release(uint pin) { (void) pin; s_magnet = 0; }
void servo_set_angle(uint pin, uint8_t angle_deg) { (void) pin; s_servo = angle_deg; }
void buzzer_on(uint pin)  { (void) pin; s_buzzer = 1; }
void buzzer_off(uint pin) { (void) pin; s_buzzer = 0; }
void rgb_led_set_color(rgb_color_t color) { s_rgb = (int) color; }
bool lcd_is_connected(void) { return true; }
bool lcd_init(void) { return true; }
void lcd_update_line(uint8_t row, const char *str) { (void) row; (void) str; }

/* ======================= laptop side ======================= */
static void post(sys_event_t ev) { (void) rtos_post_event(&ev, pdMS_TO_TICKS(50)); }

static void send_key(const char *code)
{
    sys_event_t ev;
    memset(&ev, 0, sizeof ev);
    ev.type = EV_CMD_KEY;
    strncpy(ev.data.code, code, SM_CODE_MAX_LEN - 1);
    post(ev);
}
static void send_move(move_dir_t dir)
{
    sys_event_t ev;
    memset(&ev, 0, sizeof ev);
    ev.type = EV_CMD_MOVE;
    ev.data.dir = dir;
    post(ev);
}
static void send_cell(uint8_t r, uint8_t c)
{
    sys_event_t ev;
    memset(&ev, 0, sizeof ev);
    ev.type = EV_VISION_CELL;
    ev.data.cell.row = r;
    ev.data.cell.col = c;
    post(ev);
}
static void send_simple(sys_event_type_t t)
{
    sys_event_t ev;
    memset(&ev, 0, sizeof ev);
    ev.type = t;
    post(ev);
}

/* Read Pico->laptop lines until one starts with `want` (or `alt`, if given). */
static char s_last_line[SM_TX_LINE_MAX_LEN];
static bool expect_line(const char *want, const char *alt, uint32_t timeout_ms)
{
    const TickType_t deadline = xTaskGetTickCount() + pdMS_TO_TICKS(timeout_ms);
    tx_msg_t msg;
    for (;;) {
        const TickType_t now = xTaskGetTickCount();
        if (now >= deadline) {
            return false;
        }
        if (xQueueReceive(xTxQueue, &msg, deadline - now) == pdTRUE) {
            msg.line[strcspn(msg.line, "\r\n")] = '\0';
            printf("        pico> %s\n", msg.line);
            strcpy(s_last_line, msg.line);
            if (strncmp(msg.line, want, strlen(want)) == 0 ||
                (alt != NULL && strncmp(msg.line, alt, strlen(alt)) == 0)) {
                return true;
            }
        }
    }
}

static void press_orb(bool on)
{
    s_orb_next = on ? CAP_TOUCH_EVENT_ACTIVATED : CAP_TOUCH_EVENT_RELEASED;
}

/* One step that must run its FULL duration and be confirmed by the camera. */
static void full_step(move_dir_t dir, uint32_t want_ms, uint8_t r, uint8_t c, const char *what)
{
    char msg[96];
    send_move(dir);
    bool done = expect_line("STEP_DONE", NULL, want_ms + 1000u);
    snprintf(msg, sizeof msg, "%s: STEP_DONE received", what);
    CHECK(done, msg);
    printf("        motor ran %lu ms (expected %lu)\n",
           (unsigned long) last_drive_ms(), (unsigned long) want_ms);
    snprintf(msg, sizeof msg, "%s: motor ran the FULL step (not aborted)", what);
    CHECK(last_drive_ms() + 30u >= want_ms, msg);
    send_cell(r, c);
    snprintf(msg, sizeof msg, "%s: camera confirms -> STATUS SYNCED", what);
    CHECK(expect_line("STATUS SYNCED", NULL, 500u), msg);
}

static void unlock_and_hold_orb(void)
{
    send_key("4915");
    CHECK(expect_line("OK KEY", NULL, 500u), "correct code -> OK KEY");
    press_orb(true);
    CHECK(expect_line("AUTH 1", NULL, 500u), "hand on orb -> AUTH 1");
}

static void test_task(void *arg)
{
    (void) arg;
    vTaskDelay(pdMS_TO_TICKS(200));   /* let every task start */

    printf("\n[1] Unlock (starts facing West) + edge & hardcoded wall block + first valid step\n");
    unlock_and_hold_orb();
    send_move(MOVE_DIR_DOWN); /* START (2,1) facing West: right board edge is behind START */
    CHECK(expect_line("ERR OUT_OF_BOUNDS", NULL, 500u), "DOWN off right board edge -> ERR OUT_OF_BOUNDS");
    CHECK(!s_driving, "edge block: motors never started");
    full_step(MOVE_DIR_RIGHT, PIVOT_RIGHT_90_DEG_MS, 2, 1, "RIGHT -> face north");
    send_move(MOVE_DIR_UP);   /* (2,1) facing N: Wall 1 (1,1)<->(2,1) is ahead */
    CHECK(expect_line("ERR WALL_BLOCKED", NULL, 500u), "UP into Wall 1 -> ERR WALL_BLOCKED");
    CHECK(!s_driving, "wall block: motors never started");
    full_step(MOVE_DIR_LEFT, PIVOT_LEFT_90_DEG_MS, 2, 1, "LEFT -> face west");
    full_step(MOVE_DIR_UP, STEP_FORWARD_MS, 2, 0, "UP -> (2,0)");

    printf("\n[2] Lift hand while the car is IDLE, put it back, move again\n");
    press_orb(false);
    CHECK(expect_line("AUTH 0", NULL, 500u), "hand off -> AUTH 0 (red + buzzer)");
    vTaskDelay(pdMS_TO_TICKS(100));
    press_orb(true);
    CHECK(expect_line("AUTH 1", NULL, 500u), "hand back -> AUTH 1");
    full_step(MOVE_DIR_RIGHT, PIVOT_RIGHT_90_DEG_MS, 2, 0, "RIGHT after orb off/on");

    printf("\n[3] Web RESET in the middle of a step stops the car fast\n");
    send_move(MOVE_DIR_UP);
    vTaskDelay(pdMS_TO_TICKS(150));
    CHECK(s_driving, "car is driving");
    const TickType_t reset_at = xTaskGetTickCount();
    send_simple(EV_CMD_RESET);
    vTaskDelay(pdMS_TO_TICKS(STEP_FORWARD_MS));
    const TickType_t stop_after = s_drive_stop - reset_at;
    printf("        car stopped %ld ms after RESET\n", (long) stop_after);
    CHECK(!s_driving && (long) stop_after <= 40, "motors stop within 40 ms of web RESET");
    while (xQueueReceive(xTxQueue, &(tx_msg_t){0}, 0) == pdTRUE) { }   /* flush */

    printf("\n[4] Full game to the END cell (starting facing West): limit switch + camera -> reward -> WIN\n");
    press_orb(false);
    vTaskDelay(pdMS_TO_TICKS(100));
    unlock_and_hold_orb();
    full_step(MOVE_DIR_UP,    STEP_FORWARD_MS,       2, 0, "UP    -> (2,0)");
    full_step(MOVE_DIR_RIGHT, PIVOT_RIGHT_90_DEG_MS, 2, 0, "RIGHT -> face north");
    full_step(MOVE_DIR_UP,    STEP_FORWARD_MS,       1, 0, "UP    -> (1,0)");

    /* Last step (1,0) -> (0,0) [END at ID 4]: the car presses the limit switch as it arrives. */
    send_move(MOVE_DIR_UP);
    vTaskDelay(pdMS_TO_TICKS(STEP_FORWARD_MS - 100u));
    s_limit_next = LIMIT_SWITCH_EVENT_TRIGGERED;
    CHECK(expect_line("STEP_DONE", NULL, 1000u), "last step ends at the limit switch");
    send_cell(MAZE_END_ROW, MAZE_END_COL);
    vTaskDelay(pdMS_TO_TICKS(300));
    CHECK(s_rgb == RGB_COLOR_BLUE, "reward: RGB blue");
    CHECK(s_magnet == 0, "reward: electromagnet released (plate drops)");
    CHECK(s_servo == 90, "reward: servo at 90 deg");

    const int drives_before = s_drive_count;
    const bool won = expect_line("WIN", NULL, SERVO_REWARD_MS + STEP_BACKWARD_MS + 1500u);
    vTaskDelay(pdMS_TO_TICKS(50)); /* let lower-priority feedback_task apply servo 0 deg */
    CHECK(s_drive_count == drives_before + 1, "reward: car executes 1 step back to reveal dropped plate");
    CHECK(won && strncmp(s_last_line, "WIN", 3) == 0, "WIN reported after servo + 1 step back");
    CHECK(s_servo == 0, "servo returned to 0 deg");

    printf("\n[5] Auto-Reset replays LIFO inverse of recorded steps (D, Left, D) with wait pauses -> KEYPAD_LOCKED\n");
    send_simple(EV_CMD_AUTO_RESET);
    const uint32_t auto_budget_ms = 4u * STEP_BACKWARD_MS + PIVOT_LEFT_90_DEG_MS +
                                    3u * AUTO_RESET_PAUSE_MS + 3000u;
    CHECK(expect_line("STATE KEYPAD_LOCKED", NULL, auto_budget_ms), "auto-reset completes -> KEYPAD_LOCKED");
    CHECK(s_drive_count == drives_before + 4, "1 reward step-back + 3 inverse recorded maneuvers = 4 total");

    printf("\n==== %d/%d checks passed ====\n", s_checks - s_failures, s_checks);
    fflush(stdout);
    exit(s_failures == 0 ? 0 : 1);
}

int main(void)
{
    if (!rtos_objects_init()) {
        printf("rtos_objects_init failed\n");
        return 2;
    }
    BaseType_t ok = pdPASS;
    ok &= xTaskCreate(motor_task,      TASK_NAME_MOTOR,      STACK_MOTOR_TASK,      NULL, PRIO_MOTOR_TASK,      NULL);
    ok &= xTaskCreate(sensor_task,     TASK_NAME_SENSOR,     STACK_SENSOR_TASK,     NULL, PRIO_SENSOR_TASK,     NULL);
    ok &= xTaskCreate(supervisor_task, TASK_NAME_SUPERVISOR, STACK_SUPERVISOR_TASK, NULL, PRIO_SUPERVISOR_TASK, NULL);
    ok &= xTaskCreate(feedback_task,   TASK_NAME_FEEDBACK,   STACK_FEEDBACK_TASK,   NULL, PRIO_FEEDBACK_TASK,   NULL);
    ok &= xTaskCreate(display_task,    TASK_NAME_DISPLAY,    STACK_DISPLAY_TASK,    NULL, PRIO_DISPLAY_TASK,    NULL);
    /* The test is the "laptop": it runs where comm_task would (priority 4). */
    ok &= xTaskCreate(test_task, "laptop", 2048, NULL, PRIO_COMM_TASK, NULL);
    if (ok != pdPASS) {
        printf("task creation failed\n");
        return 2;
    }
    vTaskStartScheduler();
    return 3;
}
