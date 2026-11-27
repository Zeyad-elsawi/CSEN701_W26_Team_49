/*
 * PC unit test for tasks/rtos_objects.c (Member 6).
 * Runs the real FreeRTOS kernel on Windows (MSVC-MingW simulator port).
 *   powershell -File tasks/test_host/run_test.ps1
 * Exit code 0 = all checks passed.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "rtos_objects.h"
#include "config.h"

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

/* Wait for the next event; returns EV_NONE on timeout. */
static sys_event_type_t wait_event(uint32_t timeout_ms, TickType_t *elapsed)
{
    sys_event_t ev;
    const TickType_t t0 = xTaskGetTickCount();
    if (xQueueReceive(xEventQueue, &ev, pdMS_TO_TICKS(timeout_ms)) != pdTRUE) {
        ev.type = EV_NONE;
    }
    if (elapsed) {
        *elapsed = xTaskGetTickCount() - t0;
    }
    return ev.type;
}

/* Windows tick is coarse: allow generous bounds. */
static bool near_ms(TickType_t got, uint32_t want)
{
    return got + 50u >= want && got <= want + 250u;
}

static void test_task(void *arg)
{
    (void) arg;
    TickType_t el = 0;

    printf("\n[1] Timers post EV_TIMER_* after their configured period\n");
    CHECK(rtos_timer_start(RTOS_TIMER_DESYNC), "start desync timer");
    sys_event_type_t t = wait_event(DESYNC_PAUSE_MS + 1000u, &el);
    printf("        desync fired after %lu ms\n", (unsigned long) el);
    CHECK(t == EV_TIMER_DESYNC_DONE, "EV_TIMER_DESYNC_DONE received");
    CHECK(near_ms(el, DESYNC_PAUSE_MS), "desync period ~= DESYNC_PAUSE_MS");

    CHECK(rtos_timer_start(RTOS_TIMER_SERVO), "start servo timer");
    t = wait_event(SERVO_REWARD_MS + 1000u, &el);
    printf("        servo fired after %lu ms\n", (unsigned long) el);
    CHECK(t == EV_TIMER_SERVO_DONE && near_ms(el, SERVO_REWARD_MS), "EV_TIMER_SERVO_DONE ~= SERVO_REWARD_MS");

    printf("\n[2] Stop cancels; restart re-arms from now\n");
    CHECK(rtos_timer_start(RTOS_TIMER_DESYNC), "start desync");
    vTaskDelay(pdMS_TO_TICKS(400));
    CHECK(rtos_timer_stop(RTOS_TIMER_DESYNC), "stop desync after 400 ms");
    CHECK(wait_event(DESYNC_PAUSE_MS + 500u, NULL) == EV_NONE, "no event after stop");

    CHECK(rtos_timer_start(RTOS_TIMER_DESYNC), "start desync");
    vTaskDelay(pdMS_TO_TICKS(600));
    const TickType_t restart_at = xTaskGetTickCount();
    CHECK(rtos_timer_start(RTOS_TIMER_DESYNC), "restart desync at 600 ms");
    t = wait_event(DESYNC_PAUSE_MS + 1000u, NULL);
    el = xTaskGetTickCount() - restart_at;
    printf("        fired %lu ms after restart\n", (unsigned long) el);
    CHECK(t == EV_TIMER_DESYNC_DONE && near_ms(el, DESYNC_PAUSE_MS), "restart measured from restart time");

    rtos_timer_start(RTOS_TIMER_BUZZER);
    rtos_timer_start(RTOS_TIMER_SERVO);
    rtos_timers_stop_all();
    CHECK(wait_event(BUZZER_WARNING_MS + 500u, NULL) == EV_NONE, "rtos_timers_stop_all cancels all");

    printf("\n[3] Full event queue: posts fail, timer events are NOT lost\n");
    sys_event_t dummy;
    memset(&dummy, 0, sizeof dummy);
    dummy.type = EV_CMD_PING;
    int posted = 0;
    while (rtos_post_event(&dummy, 0)) {
        posted++;
    }
    CHECK(posted == (int) EVENT_QUEUE_LEN, "queue holds EVENT_QUEUE_LEN events");
    CHECK(!rtos_post_event(&dummy, pdMS_TO_TICKS(5)), "post to full queue returns false");

    CHECK(rtos_timer_start(RTOS_TIMER_DESYNC), "start desync with full queue");
    vTaskDelay(pdMS_TO_TICKS(DESYNC_PAUSE_MS + 300u));   /* fires while full -> retries */
    /* Drain: the retried timer event may slip in as soon as one slot frees. */
    int pings = 0, desyncs = 0, others = 0;
    for (;;) {
        t = wait_event(200u, NULL);
        if (t == EV_NONE) break;
        if (t == EV_CMD_PING) pings++;
        else if (t == EV_TIMER_DESYNC_DONE) desyncs++;
        else others++;
    }
    printf("        drained %d PING, %d DESYNC_DONE, %d other\n", pings, desyncs, others);
    CHECK(pings == posted && others == 0, "all queued events preserved");
    CHECK(desyncs == 1, "desync event delivered exactly once after space freed");

    /* After a retry, the next start must use the nominal period again. */
    CHECK(rtos_timer_start(RTOS_TIMER_DESYNC), "start desync after retry");
    t = wait_event(DESYNC_PAUSE_MS + 1000u, &el);
    CHECK(t == EV_TIMER_DESYNC_DONE && near_ms(el, DESYNC_PAUSE_MS), "nominal period restored after retry");

    printf("\n[4] Display mailbox keeps only the newest message\n");
    display_msg_t a, b, got;
    memset(&a, 0, sizeof a);
    memset(&b, 0, sizeof b);
    strcpy(a.row0, "OLD");
    strcpy(b.row0, "NEW");
    rtos_display_post(&a);
    rtos_display_post(&b);
    CHECK(uxQueueMessagesWaiting(xDisplayMailbox) == 1u, "mailbox length stays 1");
    CHECK(xQueuePeek(xDisplayMailbox, &got, 0) == pdTRUE && strcmp(got.row0, "NEW") == 0, "peek returns newest");
    CHECK(xQueuePeek(xDisplayMailbox, &got, 0) == pdTRUE, "peek does not consume");

    printf("\n[5] USB mutex protects output\n");
    CHECK(rtos_usb_write("PONG\n", pdMS_TO_TICKS(10)), "rtos_usb_write with free mutex");
    CHECK(xSemaphoreTake(xUsbTxMutex, 0) == pdTRUE, "take xUsbTxMutex");
    CHECK(!rtos_usb_write("SHOULD NOT PRINT\n", 0), "write refused while mutex held");
    xSemaphoreGive(xUsbTxMutex);
    rtos_debug_printf("debug line with value %d and\nembedded newline", 42);

    printf("\n[6] Event group bits\n");
    xEventGroupSetBits(xSysEvents, BIT_ORB_ACTIVE | BIT_MOTION_ABORT);
    EventBits_t bits = xEventGroupGetBits(xSysEvents);
    CHECK((bits & BIT_ORB_ACTIVE) && (bits & BIT_MOTION_ABORT), "bits set");
    xEventGroupClearBits(xSysEvents, BIT_MOTION_ABORT);
    bits = xEventGroupGetBits(xSysEvents);
    CHECK((bits & BIT_ORB_ACTIVE) && !(bits & BIT_MOTION_ABORT), "abort cleared, orb kept");

    printf("\n[7] WCET instrumentation + stats table\n");
    rtos_job_stats_reset();
    for (int i = 0; i < 3; i++) {
        RTOS_JOB_BEGIN();
        vTaskDelay(pdMS_TO_TICKS(5 + 5 * i));
        RTOS_JOB_END(RTOS_TASK_SENSOR);
    }
    rtos_job_stats_t js;
    CHECK(rtos_job_stats_get(RTOS_TASK_SENSOR, &js), "get stats");
    printf("        jobs=%lu wcet=%lu us last=%lu us\n",
           (unsigned long) js.jobs, (unsigned long) js.wcet_us, (unsigned long) js.last_us);
    CHECK(js.jobs == 3u, "3 jobs counted");
    CHECK(js.wcet_us >= 10000u && js.wcet_us >= js.last_us, "wcet is the max (>= 15 ms job)");
    CHECK(!rtos_job_stats_get(RTOS_TASK_COUNT, &js), "out-of-range id rejected");
    CHECK(!rtos_timer_start(RTOS_TIMER_COUNT), "out-of-range timer rejected");
    rtos_stats_print();

    printf("\n==== %d/%d checks passed ====\n", s_checks - s_failures, s_checks);
    fflush(stdout);
    exit(s_failures == 0 ? 0 : 1);
}

int main(void)
{
    printf("[0] rtos_objects_init\n");
    CHECK(rtos_objects_init(), "init succeeds");
    CHECK(rtos_objects_init(), "second init is a no-op success");
    CHECK(xEventQueue && xMotorQueue && xFeedbackQueue && xTxQueue && xDisplayMailbox, "all queues created");
    CHECK(xI2cMutex && xUsbTxMutex && xSysEvents, "mutexes + event group created");
    CHECK(xBuzzerTimer && xDesyncTimer && xServoTimer, "timers created");
    CHECK(uxQueueSpacesAvailable(xEventQueue) == EVENT_QUEUE_LEN, "event queue depth");
    CHECK(uxQueueSpacesAvailable(xTxQueue) == TX_QUEUE_LEN, "tx queue depth");
    CHECK(uxQueueSpacesAvailable(xDisplayMailbox) == 1u, "mailbox depth 1");
    CHECK(xTimerGetPeriod(xBuzzerTimer) == pdMS_TO_TICKS(BUZZER_WARNING_MS), "buzzer period");
    CHECK(xTimerIsTimerActive(xDesyncTimer) == pdFALSE, "timers start stopped");
    CHECK(xEventGroupGetBits(xSysEvents) == 0u, "event bits start cleared");
    rtos_debug_printf("pre-scheduler debug print works (heap free %u)", (unsigned) xPortGetFreeHeapSize());

    /* Same pattern main.c uses: stats task + one app task, then start. */
    CHECK(rtos_stats_task_create(), "stats task created");
    if (xTaskCreate(test_task, TASK_NAME_SENSOR, 1024, NULL, PRIO_SUPERVISOR_TASK, NULL) != pdPASS) {
        printf("cannot create test task\n");
        return 2;
    }
    vTaskStartScheduler();
    printf("scheduler returned unexpectedly\n");
    return 3;
}
