/*
 * ============================================================================
 * MS_03_Team_49 — SHARED FreeRTOS OBJECTS, TIMERS, HOOKS & STATS (Member 6)
 * ============================================================================
 * See rtos_objects.h for the contract. This file:
 *   1. creates every queue / mutex / event group / software timer,
 *   2. implements the 3 one-shot timer callbacks (-> EV_TIMER_* events),
 *   3. provides thread-safe USB output (# debug lines + protocol lines),
 *   4. implements vApplicationStackOverflowHook / vApplicationMallocFailedHook,
 *   5. measures per-task WCET + stack high-water marks for the RM proof.
 *
 * Built for the Pico (default) or, with -DRTOS_HOST_TEST, against the
 * FreeRTOS Windows port for the PC unit test in tasks/test_host/.
 * ============================================================================
 */

#include "rtos_objects.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "config.h"

#ifndef RTOS_HOST_TEST
#include "pico/stdlib.h"
#include "motor_driver.h"
#include "buzzer_driver.h"
#include "rgb_led_driver.h"
#define RTOS_NOW_US()   time_us_32()
#else
#include <stdlib.h>
uint32_t rtos_host_time_us(void);          /* provided by the PC test harness */
#define RTOS_NOW_US()   rtos_host_time_us()
#endif

/* ---------------------------------------------------------------------------
 * Handles
 * ------------------------------------------------------------------------- */
QueueHandle_t      xEventQueue     = NULL;
QueueHandle_t      xMotorQueue     = NULL;
QueueHandle_t      xFeedbackQueue  = NULL;
QueueHandle_t      xTxQueue        = NULL;
QueueHandle_t      xDisplayMailbox = NULL;

SemaphoreHandle_t  xI2cMutex       = NULL;
SemaphoreHandle_t  xUsbTxMutex     = NULL;

EventGroupHandle_t xSysEvents      = NULL;

TimerHandle_t      xBuzzerTimer    = NULL;
TimerHandle_t      xDesyncTimer    = NULL;
TimerHandle_t      xServoTimer     = NULL;

/* ---------------------------------------------------------------------------
 * Private state
 * ------------------------------------------------------------------------- */
#define TIMER_RETRY_MS           10u   /* re-post interval if xEventQueue was full */
#define TIMER_CMD_WAIT_MS        10u   /* max wait on the timer command queue */
#define USB_DEBUG_WAIT_MS        20u   /* max wait for xUsbTxMutex in debug prints */
#define DEBUG_LINE_MAX           96u
#define STATS_TASK_PRIO          1u    /* lowest app priority (with display_task) */
#define STATS_MAX_TASKS          16u

typedef struct {
    TimerHandle_t   *handle;
    const char      *name;
    uint32_t         period_ms;
    sys_event_type_t event;
} rtos_timer_desc_t;

static const rtos_timer_desc_t k_timers[RTOS_TIMER_COUNT] = {
    [RTOS_TIMER_BUZZER] = { &xBuzzerTimer, "tmrBuzzer", BUZZER_WARNING_MS, EV_TIMER_BUZZER_DONE },
    [RTOS_TIMER_DESYNC] = { &xDesyncTimer, "tmrDesync", DESYNC_PAUSE_MS,   EV_TIMER_DESYNC_DONE },
    [RTOS_TIMER_SERVO]  = { &xServoTimer,  "tmrServo",  SERVO_REWARD_MS,   EV_TIMER_SERVO_DONE  },
};

static const char *const k_task_names[RTOS_TASK_COUNT] = {
    [RTOS_TASK_MOTOR]      = TASK_NAME_MOTOR,
    [RTOS_TASK_SENSOR]     = TASK_NAME_SENSOR,
    [RTOS_TASK_COMM]       = TASK_NAME_COMM,
    [RTOS_TASK_SUPERVISOR] = TASK_NAME_SUPERVISOR,
    [RTOS_TASK_FEEDBACK]   = TASK_NAME_FEEDBACK,
    [RTOS_TASK_DISPLAY]    = TASK_NAME_DISPLAY,
};

static bool             s_initialised;
static rtos_job_stats_t s_job[RTOS_TASK_COUNT];   /* guarded by critical sections */

/* Diagnostic counters (guarded by critical sections) */
static uint32_t s_event_drops;     /* rtos_post_event*() found xEventQueue full */
static uint32_t s_timer_retries;   /* timer callback had to retry its post */
static uint32_t s_debug_drops;     /* debug line skipped: USB mutex busy */

/* Debug line buffer: only touched while holding xUsbTxMutex (or pre-scheduler). */
static char     s_debug_buf[DEBUG_LINE_MAX];

/* Fault record, readable with a debugger after a hook fired. */
volatile const char *g_rtos_fault_reason = NULL;
volatile char        g_rtos_fault_task[configMAX_TASK_NAME_LEN];

static inline void prv_count(uint32_t *counter)
{
    taskENTER_CRITICAL();
    (*counter)++;
    taskEXIT_CRITICAL();
}

static inline bool prv_scheduler_running(void)
{
    return xTaskGetSchedulerState() == taskSCHEDULER_RUNNING;
}

/* ---------------------------------------------------------------------------
 * Software timer callback (runs in the Timer daemon task, priority 7)
 * Must never block: post with 0 wait, retry via the timer itself if full.
 * ------------------------------------------------------------------------- */
static void prv_timer_callback(TimerHandle_t timer)
{
    const uintptr_t id = (uintptr_t) pvTimerGetTimerID(timer);
    if (id >= (uintptr_t) RTOS_TIMER_COUNT) {
        return;
    }

    sys_event_t ev;
    memset(&ev, 0, sizeof ev);
    ev.type = k_timers[id].event;

    if (xQueueSendToBack(xEventQueue, &ev, 0) != pdPASS) {
        /* Never lose a timer event (a lost EV_TIMER_DESYNC_DONE would leave
         * the game paused forever): fire again shortly. rtos_timer_start()
         * restores the nominal period next time. */
        prv_count(&s_timer_retries);
        (void) xTimerChangePeriod(timer, pdMS_TO_TICKS(TIMER_RETRY_MS), 0);
    }
}

/* ---------------------------------------------------------------------------
 * Initialisation
 * ------------------------------------------------------------------------- */
static bool prv_check(const void *handle, const char *what)
{
    if (handle == NULL) {
        printf("# RTOS: failed to create %s (heap %u B free)\n",
               what, (unsigned) xPortGetFreeHeapSize());
        return false;
    }
    return true;
}

bool rtos_objects_init(void)
{
    if (s_initialised) {
        return true;
    }

    bool ok = true;

    /* Queues — item sizes come straight from Contract C (sm_types.h) */
    xEventQueue     = xQueueCreate(EVENT_QUEUE_LEN,     sizeof(sys_event_t));
    xMotorQueue     = xQueueCreate(MOTOR_QUEUE_LEN,     sizeof(motor_cmd_t));
    xFeedbackQueue  = xQueueCreate(FEEDBACK_QUEUE_LEN,  sizeof(feedback_cmd_t));
    xTxQueue        = xQueueCreate(TX_QUEUE_LEN,        sizeof(tx_msg_t));
    xDisplayMailbox = xQueueCreate(DISPLAY_MAILBOX_LEN, sizeof(display_msg_t));
    ok &= prv_check(xEventQueue,     "xEventQueue");
    ok &= prv_check(xMotorQueue,     "xMotorQueue");
    ok &= prv_check(xFeedbackQueue,  "xFeedbackQueue");
    ok &= prv_check(xTxQueue,        "xTxQueue");
    ok &= prv_check(xDisplayMailbox, "xDisplayMailbox");

    /* Mutexes (not binary semaphores: we want priority inheritance) */
    xI2cMutex   = xSemaphoreCreateMutex();
    xUsbTxMutex = xSemaphoreCreateMutex();
    ok &= prv_check(xI2cMutex,   "xI2cMutex");
    ok &= prv_check(xUsbTxMutex, "xUsbTxMutex");

    /* Event group: orb level starts cleared (no hand), no abort pending */
    xSysEvents = xEventGroupCreate();
    ok &= prv_check(xSysEvents, "xSysEvents");

    /* One-shot software timers; timer ID = rtos_timer_id_t index */
    for (uintptr_t i = 0; i < (uintptr_t) RTOS_TIMER_COUNT; i++) {
        *k_timers[i].handle = xTimerCreate(k_timers[i].name,
                                           pdMS_TO_TICKS(k_timers[i].period_ms),
                                           pdFALSE,           /* one-shot */
                                           (void *) i,
                                           prv_timer_callback);
        ok &= prv_check(*k_timers[i].handle, k_timers[i].name);
    }

    if (!ok) {
        return false;
    }

#if configQUEUE_REGISTRY_SIZE > 0
    vQueueAddToRegistry(xEventQueue,     "xEventQueue");
    vQueueAddToRegistry(xMotorQueue,     "xMotorQueue");
    vQueueAddToRegistry(xFeedbackQueue,  "xFeedbackQueue");
    vQueueAddToRegistry(xTxQueue,        "xTxQueue");
    vQueueAddToRegistry(xDisplayMailbox, "xDisplayMbox");
    vQueueAddToRegistry(xI2cMutex,       "xI2cMutex");
    vQueueAddToRegistry(xUsbTxMutex,     "xUsbTxMutex");
#endif

    s_initialised = true;
    return true;
}

/* ---------------------------------------------------------------------------
 * Timers
 * ------------------------------------------------------------------------- */
bool rtos_timer_start(rtos_timer_id_t id)
{
    if (!s_initialised || id >= RTOS_TIMER_COUNT) {
        return false;
    }
    const TickType_t wait = prv_scheduler_running() ? pdMS_TO_TICKS(TIMER_CMD_WAIT_MS) : 0;
    /* xTimerChangePeriod also (re)starts the timer from now and undoes any
     * TIMER_RETRY_MS period left over from a retried callback. */
    return xTimerChangePeriod(*k_timers[id].handle,
                              pdMS_TO_TICKS(k_timers[id].period_ms),
                              wait) == pdPASS;
}

bool rtos_timer_stop(rtos_timer_id_t id)
{
    if (!s_initialised || id >= RTOS_TIMER_COUNT) {
        return false;
    }
    const TickType_t wait = prv_scheduler_running() ? pdMS_TO_TICKS(TIMER_CMD_WAIT_MS) : 0;
    return xTimerStop(*k_timers[id].handle, wait) == pdPASS;
}

void rtos_timers_stop_all(void)
{
    for (int i = 0; i < (int) RTOS_TIMER_COUNT; i++) {
        (void) rtos_timer_stop((rtos_timer_id_t) i);
    }
}

/* ---------------------------------------------------------------------------
 * Event / mailbox helpers
 * ------------------------------------------------------------------------- */
bool rtos_post_event(const sys_event_t *ev, TickType_t wait)
{
    if (ev == NULL || xEventQueue == NULL) {
        return false;
    }
    if (xQueueSendToBack(xEventQueue, ev, wait) != pdPASS) {
        prv_count(&s_event_drops);
        return false;
    }
    return true;
}

bool rtos_post_event_from_isr(const sys_event_t *ev, BaseType_t *higher_prio_woken)
{
    if (ev == NULL || xEventQueue == NULL) {
        return false;
    }
    if (xQueueSendToBackFromISR(xEventQueue, ev, higher_prio_woken) != pdPASS) {
        const UBaseType_t saved = taskENTER_CRITICAL_FROM_ISR();
        s_event_drops++;
        taskEXIT_CRITICAL_FROM_ISR(saved);
        return false;
    }
    return true;
}

void rtos_display_post(const display_msg_t *msg)
{
    if (msg != NULL && xDisplayMailbox != NULL) {
        (void) xQueueOverwrite(xDisplayMailbox, msg);   /* never blocks */
    }
}

/* ---------------------------------------------------------------------------
 * USB output
 * ------------------------------------------------------------------------- */
bool rtos_usb_write(const char *line, TickType_t wait)
{
    if (line == NULL) {
        return false;
    }
    const bool locked = prv_scheduler_running() && xUsbTxMutex != NULL;
    if (locked && xSemaphoreTake(xUsbTxMutex, wait) != pdTRUE) {
        return false;
    }
    fputs(line, stdout);
    fflush(stdout);
    if (locked) {
        (void) xSemaphoreGive(xUsbTxMutex);
    }
    return true;
}

void rtos_debug_printf(const char *fmt, ...)
{
    if (fmt == NULL) {
        return;
    }
    /* Before the scheduler runs there is only one thread: no lock needed. */
    const bool locked = prv_scheduler_running() && xUsbTxMutex != NULL;
    if (locked && xSemaphoreTake(xUsbTxMutex, pdMS_TO_TICKS(USB_DEBUG_WAIT_MS)) != pdTRUE) {
        prv_count(&s_debug_drops);
        return;
    }

    va_list ap;
    va_start(ap, fmt);
    (void) vsnprintf(s_debug_buf, sizeof s_debug_buf, fmt, ap);
    va_end(ap);

    /* A '\n' inside the text would start a non-'#' line and confuse the
     * protocol parser on the laptop: flatten it. */
    for (char *p = s_debug_buf; *p != '\0'; p++) {
        if (*p == '\n' || *p == '\r') {
            *p = ' ';
        }
    }
    printf("# %s\n", s_debug_buf);
    fflush(stdout);

    if (locked) {
        (void) xSemaphoreGive(xUsbTxMutex);
    }
}

/* ---------------------------------------------------------------------------
 * Run-time counter + job (WCET) statistics
 * ------------------------------------------------------------------------- */
unsigned long rtos_runtime_counter_us(void)
{
    return (unsigned long) RTOS_NOW_US();
}

#if RTOS_STATS_ENABLE
uint32_t rtos_job_begin(void)
{
    return RTOS_NOW_US();
}

void rtos_job_end(rtos_task_id_t id, uint32_t start_us)
{
    if (id >= RTOS_TASK_COUNT) {
        return;
    }
    const uint32_t dt = RTOS_NOW_US() - start_us;   /* wrap-safe unsigned diff */

    taskENTER_CRITICAL();
    rtos_job_stats_t *s = &s_job[id];
    s->last_us   = dt;
    s->total_us += dt;
    s->jobs++;
    if (dt > s->wcet_us) {
        s->wcet_us = dt;
    }
    taskEXIT_CRITICAL();
}
#endif

bool rtos_job_stats_get(rtos_task_id_t id, rtos_job_stats_t *out)
{
    if (id >= RTOS_TASK_COUNT || out == NULL) {
        return false;
    }
    taskENTER_CRITICAL();
    *out = s_job[id];
    taskEXIT_CRITICAL();
    return true;
}

void rtos_job_stats_reset(void)
{
    taskENTER_CRITICAL();
    memset(s_job, 0, sizeof s_job);
    taskEXIT_CRITICAL();
}

static int prv_task_id_from_name(const char *name)
{
    for (int i = 0; i < (int) RTOS_TASK_COUNT; i++) {
        if (strcmp(name, k_task_names[i]) == 0) {
            return i;
        }
    }
    return -1;
}

void rtos_stats_print(void)
{
    const UBaseType_t capacity = uxTaskGetNumberOfTasks();
    if (capacity == 0u || capacity > STATS_MAX_TASKS) {
        return;
    }
    TaskStatus_t *tasks = pvPortMalloc(capacity * sizeof(TaskStatus_t));
    if (tasks == NULL) {
        return;
    }

    configRUN_TIME_COUNTER_TYPE total_runtime = 0;
    const UBaseType_t n = uxTaskGetSystemState(tasks, capacity, &total_runtime);

    /* Sort by priority, highest first, so the table reads like the RM table. */
    for (UBaseType_t i = 1; i < n; i++) {
        TaskStatus_t key = tasks[i];
        UBaseType_t j = i;
        while (j > 0 && tasks[j - 1].uxCurrentPriority < key.uxCurrentPriority) {
            tasks[j] = tasks[j - 1];
            j--;
        }
        tasks[j] = key;
    }

    uint32_t ev_drops, tmr_retries, dbg_drops;
    taskENTER_CRITICAL();
    ev_drops = s_event_drops;
    tmr_retries = s_timer_retries;
    dbg_drops = s_debug_drops;
    taskEXIT_CRITICAL();

    rtos_debug_printf("STATS t=%lus heap_free=%u heap_min=%u ev_drop=%lu tmr_retry=%lu dbg_drop=%lu",
                      (unsigned long) (xTaskGetTickCount() / configTICK_RATE_HZ),
                      (unsigned) xPortGetFreeHeapSize(),
                      (unsigned) xPortGetMinimumEverFreeHeapSize(),
                      (unsigned long) ev_drops, (unsigned long) tmr_retries,
                      (unsigned long) dbg_drops);
    rtos_debug_printf("%-10s %2s %8s %6s %9s %8s %7s",
                      "task", "P", "free_wds", "cpu%", "wcet_us", "avg_us", "jobs");

    for (UBaseType_t i = 0; i < n; i++) {
        /* CPU share in 0.1 % units (64-bit to avoid overflow) */
        const unsigned long permille = (total_runtime > 0u)
            ? (unsigned long) (((uint64_t) tasks[i].ulRunTimeCounter * 1000u) / total_runtime)
            : 0ul;

        const int id = prv_task_id_from_name(tasks[i].pcTaskName);
        rtos_job_stats_t js;
        memset(&js, 0, sizeof js);
        if (id >= 0) {
            (void) rtos_job_stats_get((rtos_task_id_t) id, &js);
        }
        const unsigned long avg = (js.jobs > 0u) ? (unsigned long) (js.total_us / js.jobs) : 0ul;

        rtos_debug_printf("%-10s %2u %8lu %4lu.%lu %9lu %8lu %7lu",
                          tasks[i].pcTaskName,
                          (unsigned) tasks[i].uxCurrentPriority,
                          (unsigned long) tasks[i].usStackHighWaterMark,
                          permille / 10u, permille % 10u,
                          (unsigned long) js.wcet_us, avg, (unsigned long) js.jobs);
    }

    vPortFree(tasks);
}

#if RTOS_STATS_ENABLE
static void prv_stats_task(void *arg)
{
    (void) arg;
    TickType_t last = xTaskGetTickCount();
    for (;;) {
        vTaskDelayUntil(&last, pdMS_TO_TICKS(RTOS_STATS_PERIOD_MS));
        rtos_stats_print();
    }
}
#endif

bool rtos_stats_task_create(void)
{
#if RTOS_STATS_ENABLE
    return xTaskCreate(prv_stats_task, TASK_NAME_STATS, STACK_STATS_TASK,
                       NULL, STATS_TASK_PRIO, NULL) == pdPASS;
#else
    return true;
#endif
}

/* ---------------------------------------------------------------------------
 * Kernel hooks — fail SAFE: interrupts off, motors stopped, buzzer off,
 * RGB magenta (= firmware fault, distinct from every game colour), halt.
 * ------------------------------------------------------------------------- */
static void prv_fail_safe_halt(const char *reason, const char *task_name)
{
    taskDISABLE_INTERRUPTS();

    g_rtos_fault_reason = reason;
    size_t i = 0;
    if (task_name != NULL) {
        for (; i + 1 < sizeof g_rtos_fault_task && task_name[i] != '\0'; i++) {
            g_rtos_fault_task[i] = task_name[i];
        }
    }
    g_rtos_fault_task[i] = '\0';

#ifndef RTOS_HOST_TEST
    car_stop();
    buzzer_off(BUZZER_PIN);
    rgb_led_set_color(RGB_COLOR_MAGENTA);
    for (;;) {
        __asm volatile ("nop");   /* attach a debugger: inspect g_rtos_fault_* */
    }
#else
    fprintf(stderr, "FATAL %s in %s\n", reason, (const char *) g_rtos_fault_task);
    abort();
#endif
}

/* configCHECK_FOR_STACK_OVERFLOW == 2: called from the context switch when a
 * task's stack canary is corrupted. Increase that task's STACK_* size. */
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    (void) xTask;
    prv_fail_safe_halt("STACK OVERFLOW", pcTaskName);
}

/* configUSE_MALLOC_FAILED_HOOK == 1: heap_4 is exhausted. Raise
 * configTOTAL_HEAP_SIZE or shrink stacks/queues. */
void vApplicationMallocFailedHook(void)
{
    if (!prv_scheduler_running()) {
        /* Start-up: interrupts still on, USB can still report the cause.
         * No current task may exist yet, so don't ask for its name. */
        printf("# RTOS FATAL: heap exhausted (configTOTAL_HEAP_SIZE=%u)\n",
               (unsigned) configTOTAL_HEAP_SIZE);
        fflush(stdout);
        prv_fail_safe_halt("MALLOC FAILED", "main/init");
    }
    prv_fail_safe_halt("MALLOC FAILED", pcTaskGetName(NULL));
}
