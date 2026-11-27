/*
 * PC test for Member 5's tasks: sensor_task, feedback_task, display_task.
 * Runs the REAL task code and the real rtos_objects.c on the real FreeRTOS
 * kernel (Windows MSVC-MingW simulator port). Only the HAL drivers are faked,
 * so the test can press buttons and watch actuators.
 *   powershell -File tasks/test_host/run_test_m5.ps1
 * Exit code 0 = all checks passed.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "rtos_objects.h"
#include "config.h"

#include "sensor_task.h"
#include "feedback_task.h"
#include "display_task.h"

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

/* --- host clock for rtos_objects.c --- */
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

/* ======================= fake sensor drivers ======================= */
/* The test sets *_next to an edge; the next *_sample() call returns it once. */
static volatile bool s_orb_stable;
static volatile int  s_orb_next, s_limit_next, s_button_next;
static volatile unsigned s_sensor_polls;

cap_touch_event_t cap_touch_sample(uint pin)
{
    (void) pin;
    s_sensor_polls++;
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

/* ======================= fake actuator drivers ======================= */
static volatile int s_magnet = -1;     /* 1 hold, 0 released, -1 never set */
static volatile int s_servo  = -1;
static volatile int s_buzzer = -1;     /* 1 on, 0 off */
static volatile int s_rgb    = -1;

void electromagnet_hold(uint pin)    { (void) pin; s_magnet = 1; }
void electromagnet_release(uint pin) { (void) pin; s_magnet = 0; }
void servo_set_angle(uint pin, uint8_t angle_deg) { (void) pin; s_servo = angle_deg > 180u ? 180 : angle_deg; }
void buzzer_on(uint pin)  { (void) pin; s_buzzer = 1; }
void buzzer_off(uint pin) { (void) pin; s_buzzer = 0; }
void rgb_led_set_color(rgb_color_t color) { s_rgb = (int) color; }

/* ======================= fake LCD driver ======================= */
static volatile bool s_lcd_connected = true;
static volatile bool s_lcd_plugged   = true;   /* what lcd_init() will find */
static volatile int  s_lcd_inits;
static volatile int  s_lcd_writes;
static volatile int  s_lcd_unlocked_calls;     /* LCD used WITHOUT xI2cMutex */
static char s_lcd_rows[2][17];

/* If WE can take the mutex, nobody was holding it -> the caller forgot it. */
static void check_i2c_lock(void)
{
    if (xSemaphoreTake(xI2cMutex, 0) == pdTRUE) {
        s_lcd_unlocked_calls++;
        xSemaphoreGive(xI2cMutex);
    }
}
bool lcd_is_connected(void) { return s_lcd_connected; }
bool lcd_init(void)
{
    check_i2c_lock();
    s_lcd_inits++;
    s_lcd_connected = s_lcd_plugged;
    return s_lcd_connected;
}
void lcd_update_line(uint8_t row, const char *str)
{
    check_i2c_lock();
    if (row < 2u) {
        strncpy(s_lcd_rows[row], str, 16);
        s_lcd_rows[row][16] = '\0';
        s_lcd_writes++;
    }
}

/* ======================= helpers ======================= */
static sys_event_type_t wait_event(uint32_t timeout_ms)
{
    sys_event_t ev;
    if (xQueueReceive(xEventQueue, &ev, pdMS_TO_TICKS(timeout_ms)) != pdTRUE) {
        return EV_NONE;
    }
    return ev.type;
}
static EventBits_t bits(void) { return xEventGroupGetBits(xSysEvents); }
static void clear_abort(void) { xEventGroupClearBits(xSysEvents, BIT_MOTION_ABORT); } /* what motor_task does */
static void send_feedback(const feedback_cmd_t *c)
{
    xQueueSendToBack(xFeedbackQueue, c, portMAX_DELAY);
    vTaskDelay(pdMS_TO_TICKS(30));
}

static void test_task(void *arg)
{
    (void) arg;
    sys_event_type_t e;

    /* ---------------- sensor_task ---------------- */
    printf("\n[1] sensor_task: start-up orb level is published once\n");
    e = wait_event(200);
    CHECK(e == EV_ORB_ON, "EV_ORB_ON posted at start (hand already on orb)");
    CHECK(bits() & BIT_ORB_ACTIVE, "BIT_ORB_ACTIVE set at start");
    CHECK(wait_event(150) == EV_NONE, "no repeated events while nothing changes");

    printf("\n[2] orb released\n");
    s_orb_next = CAP_TOUCH_EVENT_RELEASED;
    CHECK(wait_event(200) == EV_ORB_OFF, "EV_ORB_OFF posted");
    CHECK(!(bits() & BIT_ORB_ACTIVE), "BIT_ORB_ACTIVE cleared");
    CHECK(bits() & BIT_MOTION_ABORT, "BIT_MOTION_ABORT set (stop the car)");
    clear_abort();

    printf("\n[3] orb touched again\n");
    s_orb_next = CAP_TOUCH_EVENT_ACTIVATED;
    CHECK(wait_event(200) == EV_ORB_ON, "EV_ORB_ON posted");
    CHECK(bits() & BIT_ORB_ACTIVE, "BIT_ORB_ACTIVE set");
    CHECK(!(bits() & BIT_MOTION_ABORT), "no abort on orb ON");

    printf("\n[4] limit switch hit / released\n");
    s_limit_next = LIMIT_SWITCH_EVENT_TRIGGERED;
    CHECK(wait_event(200) == EV_LIMIT_HIT, "EV_LIMIT_HIT posted");
    CHECK(bits() & BIT_MOTION_ABORT, "BIT_MOTION_ABORT set on limit hit");
    clear_abort();
    s_limit_next = LIMIT_SWITCH_EVENT_RELEASED;
    CHECK(wait_event(200) == EV_LIMIT_RELEASED, "EV_LIMIT_RELEASED posted");
    CHECK(!(bits() & BIT_MOTION_ABORT), "no abort on limit release");

    printf("\n[5] reset button pressed / released\n");
    s_button_next = BUTTON_EVENT_PRESSED;
    CHECK(wait_event(200) == EV_RESET_PRESSED, "EV_RESET_PRESSED posted");
    CHECK(bits() & BIT_MOTION_ABORT, "BIT_MOTION_ABORT set on reset");
    clear_abort();
    s_button_next = BUTTON_EVENT_RELEASED;
    CHECK(wait_event(150) == EV_NONE, "button release posts nothing");

    printf("\n[6] two edges in the same 20 ms period\n");
    s_orb_next = CAP_TOUCH_EVENT_RELEASED;
    s_button_next = BUTTON_EVENT_PRESSED;
    CHECK(wait_event(200) == EV_RESET_PRESSED, "reset is posted first ...");
    CHECK(wait_event(200) == EV_ORB_OFF, "... then the orb edge");
    clear_abort();
    s_orb_next = CAP_TOUCH_EVENT_ACTIVATED;
    (void) wait_event(200);

    printf("\n[7] period is 20 ms (vTaskDelayUntil)\n");
    unsigned p0 = s_sensor_polls;
    vTaskDelay(pdMS_TO_TICKS(1000));
    unsigned polls = s_sensor_polls - p0;
    printf("        %u polls in 1000 ms\n", polls);
    CHECK(polls >= 45u && polls <= 55u, "about 50 polls per second");

    /* ---------------- feedback_task ---------------- */
    printf("\n[8] feedback_task: a full command\n");
    feedback_cmd_t c;
    memset(&c, 0, sizeof c);
    c.set_rgb = true;           c.rgb_color = RGB_COLOR_GREEN;
    c.set_buzzer = true;        c.buzzer_on = true;
    c.set_electromagnet = true; c.electromagnet_hold = true;
    c.set_servo = true;         c.servo_angle_deg = 90;
    send_feedback(&c);
    CHECK(s_rgb == RGB_COLOR_GREEN, "RGB green");
    CHECK(s_buzzer == 1, "buzzer on");
    CHECK(s_magnet == 1, "electromagnet holding");
    CHECK(s_servo == 90, "servo 90 deg");

    printf("\n[9] only the fields with set_* = true change\n");
    memset(&c, 0, sizeof c);
    c.set_buzzer = true; c.buzzer_on = false;
    send_feedback(&c);
    CHECK(s_buzzer == 0, "buzzer off");
    CHECK(s_rgb == RGB_COLOR_GREEN && s_magnet == 1 && s_servo == 90, "RGB / magnet / servo untouched");

    printf("\n[10] reward release\n");
    memset(&c, 0, sizeof c);
    c.set_electromagnet = true; c.electromagnet_hold = false;
    c.set_servo = true;         c.servo_angle_deg = 0;
    c.set_rgb = true;           c.rgb_color = RGB_COLOR_BLUE;
    send_feedback(&c);
    CHECK(s_magnet == 0, "electromagnet released (plate drops)");
    CHECK(s_servo == 0, "servo back to 0 deg");
    CHECK(s_rgb == RGB_COLOR_BLUE, "RGB blue");

    printf("\n[11] invalid colour is ignored\n");
    memset(&c, 0, sizeof c);
    c.set_rgb = true; c.rgb_color = (rgb_color_t) 99;
    send_feedback(&c);
    CHECK(s_rgb == RGB_COLOR_BLUE, "RGB unchanged");

    printf("\n[12] a burst of 8 commands (queue depth) is fully applied\n");
    for (int i = 0; i < (int) FEEDBACK_QUEUE_LEN; i++) {
        memset(&c, 0, sizeof c);
        c.set_servo = true; c.servo_angle_deg = (uint8_t) (10 * (i + 1));
        xQueueSendToBack(xFeedbackQueue, &c, portMAX_DELAY);
    }
    vTaskDelay(pdMS_TO_TICKS(50));
    CHECK(s_servo == 80, "last command of the burst wins");
    CHECK(uxQueueMessagesWaiting(xFeedbackQueue) == 0u, "queue drained");

    /* ---------------- display_task ---------------- */
    printf("\n[13] display_task: nothing posted yet -> LCD untouched\n");
    CHECK(s_lcd_writes == 0, "no LCD writes before the first message");

    printf("\n[14] newest message is shown within one period\n");
    display_msg_t m;
    memset(&m, 0, sizeof m);
    strcpy(m.row0, "Team 49 - MS_03");
    strcpy(m.row1, "Enter Code");
    rtos_display_post(&m);
    strcpy(m.row1, "Unlocked!");          /* overwrite: only the newest counts */
    rtos_display_post(&m);
    vTaskDelay(pdMS_TO_TICKS(600));
    CHECK(strcmp(s_lcd_rows[0], "Team 49 - MS_03") == 0, "row 0 shown");
    CHECK(strcmp(s_lcd_rows[1], "Unlocked!") == 0, "row 1 shows the NEWEST text");
    CHECK(s_lcd_unlocked_calls == 0, "LCD only used while holding xI2cMutex");

    printf("\n[15] rows without a terminator are cut to 16 characters\n");
    memset(&m, 'X', sizeof m);
    rtos_display_post(&m);
    vTaskDelay(pdMS_TO_TICKS(600));
    CHECK(strlen(s_lcd_rows[0]) == 16u && strlen(s_lcd_rows[1]) == 16u, "16 characters, no overflow");

    printf("\n[16] unplugged LCD is re-initialised after about 5 s\n");
    s_lcd_connected = false;
    int inits0 = s_lcd_inits;
    vTaskDelay(pdMS_TO_TICKS(3500));
    CHECK(s_lcd_inits == inits0, "no retry before 5 s");
    vTaskDelay(pdMS_TO_TICKS(2500));
    CHECK(s_lcd_inits == inits0 + 1, "exactly one retry after ~5 s");
    CHECK(s_lcd_connected, "LCD back online");
    CHECK(s_lcd_unlocked_calls == 0, "lcd_init() also under xI2cMutex");

    /* ---------------- RM instrumentation ---------------- */
    printf("\n[17] job statistics recorded for the RM table\n");
    rtos_job_stats_t js;
    CHECK(rtos_job_stats_get(RTOS_TASK_SENSOR, &js) && js.jobs > 100u, "sensor jobs measured");
    printf("        sensor   jobs=%lu wcet=%lu us\n", (unsigned long) js.jobs, (unsigned long) js.wcet_us);
    CHECK(rtos_job_stats_get(RTOS_TASK_FEEDBACK, &js) && js.jobs >= 12u, "feedback jobs measured");
    printf("        feedback jobs=%lu wcet=%lu us\n", (unsigned long) js.jobs, (unsigned long) js.wcet_us);
    CHECK(rtos_job_stats_get(RTOS_TASK_DISPLAY, &js) && js.jobs > 10u, "display jobs measured");
    printf("        display  jobs=%lu wcet=%lu us\n", (unsigned long) js.jobs, (unsigned long) js.wcet_us);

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
    s_orb_stable = true;   /* hand already on the orb at power-up */

    BaseType_t ok = pdPASS;
    ok &= xTaskCreate(sensor_task,   TASK_NAME_SENSOR,   STACK_SENSOR_TASK,   NULL, PRIO_SENSOR_TASK,   NULL);
    ok &= xTaskCreate(feedback_task, TASK_NAME_FEEDBACK, STACK_FEEDBACK_TASK, NULL, PRIO_FEEDBACK_TASK, NULL);
    ok &= xTaskCreate(display_task,  TASK_NAME_DISPLAY,  STACK_DISPLAY_TASK,  NULL, PRIO_DISPLAY_TASK,  NULL);
    /* The test plays supervisor_task: same priority, reads xEventQueue. */
    ok &= xTaskCreate(test_task, TASK_NAME_SUPERVISOR, 2048, NULL, PRIO_SUPERVISOR_TASK, NULL);
    if (ok != pdPASS) {
        printf("cannot create tasks\n");
        return 2;
    }
    vTaskStartScheduler();
    printf("scheduler returned unexpectedly\n");
    return 3;
}
