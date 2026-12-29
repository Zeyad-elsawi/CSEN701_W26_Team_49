/*
 * ============================================================================
 * sensor_task.c — FreeRTOS SENSOR POLLING TASK (Owner: Member 5)
 * ============================================================================
 * See sensor_task.h for the behaviour. Rules followed (Tutorial 7, A9):
 *   - periodic with vTaskDelayUntil (no drift, no sleep_ms)
 *   - blocks every period, so lower-priority tasks always get CPU time
 *   - shares data only through xSysEvents and xEventQueue (no shared globals)
 * ============================================================================
 */

#include "sensor_task.h"

#include <string.h>

#include "FreeRTOS.h"
#include "task.h"
#include "event_groups.h"

#include "rtos_objects.h"
#include "sm_types.h"
#include "config.h"

#include "cap_touch_sensor.h"
#include "limit_switch.h"
#include "button_driver.h"

/* If xEventQueue is full, wait at most half a period so the 20 ms rhythm is
 * kept. A drop is counted by rtos_post_event() and shown in the STATS table. */
#define SENSOR_POST_WAIT_MS   ( SENSOR_PERIOD_MS / 2u )

static void post_event(sys_event_type_t type)
{
    sys_event_t ev;
    memset(&ev, 0, sizeof ev);
    ev.type = type;
    (void) rtos_post_event(&ev, pdMS_TO_TICKS(SENSOR_POST_WAIT_MS));
}

/* Stop any running step as fast as possible: motor_task polls this bit every
 * MOTOR_TICK_MS (10 ms) and clears it when it acts on it. */
static void request_motion_abort(void)
{
    (void) xEventGroupSetBits(xSysEvents, BIT_MOTION_ABORT);
}

/* Reset button first: the supervisor then handles any orb / limit edge of the
 * same period in the freshly reset state. */
static void poll_reset_button(void)
{
    if (button_sample(RESET_BUTTON_PIN) == BUTTON_EVENT_PRESSED) {
        request_motion_abort();
        post_event(EV_RESET_PRESSED);
    }
    /* BUTTON_EVENT_RELEASED: nothing to report. */
}

static void poll_orb(void)
{
#if ORB_ALWAYS_ON
    return;
#elif UI_ORB_CONTROL
    /* Keep physical cap_touch_sensor polling intact without letting floating wire noise
     * override the Web UI ORB ON/OFF toggle button. */
    (void) cap_touch_sample(CAP_TOUCH_PIN);
    return;
#else
    switch (cap_touch_sample(CAP_TOUCH_PIN)) {
    case CAP_TOUCH_EVENT_ACTIVATED:
        (void) xEventGroupSetBits(xSysEvents, BIT_ORB_ACTIVE);
        post_event(EV_ORB_ON);
        break;
    case CAP_TOUCH_EVENT_RELEASED:
        (void) xEventGroupClearBits(xSysEvents, BIT_ORB_ACTIVE);
        request_motion_abort();
        post_event(EV_ORB_OFF);
        break;
    case CAP_TOUCH_EVENT_NONE:
    default:
        break;
    }
#endif
}

static void poll_limit_switch(void)
{
    switch (limit_switch_sample(LIMIT_SWITCH_PIN)) {
    case LIMIT_SWITCH_EVENT_TRIGGERED:
        request_motion_abort();
        post_event(EV_LIMIT_HIT);
        break;
    case LIMIT_SWITCH_EVENT_RELEASED:
        post_event(EV_LIMIT_RELEASED);
        break;
    case LIMIT_SWITCH_EVENT_NONE:
    default:
        break;
    }
}

void sensor_task(void *params)
{
    (void) params;

    /* The drivers latched the real orb level in cap_touch_init() (main.c), and
     * cap_touch_sample() only reports changes. Publish that start-up level
     * once so BIT_ORB_ACTIVE and the supervisor agree from the first tick. */
#if ORB_ALWAYS_ON
    (void) xEventGroupSetBits(xSysEvents, BIT_ORB_ACTIVE);
    post_event(EV_ORB_ON);
#elif UI_ORB_CONTROL
    (void) cap_touch_get_stable();
    (void) xEventGroupClearBits(xSysEvents, BIT_ORB_ACTIVE);
#else
    if (cap_touch_get_stable()) {
        (void) xEventGroupSetBits(xSysEvents, BIT_ORB_ACTIVE);
        post_event(EV_ORB_ON);
    } else {
        (void) xEventGroupClearBits(xSysEvents, BIT_ORB_ACTIVE);
    }
#endif

    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SENSOR_PERIOD_MS));
        RTOS_JOB_BEGIN();

        poll_reset_button();
        poll_orb();
        poll_limit_switch();

        RTOS_JOB_END(RTOS_TASK_SENSOR);
    }
}
