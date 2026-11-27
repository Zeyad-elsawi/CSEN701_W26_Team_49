#ifndef MS03_RTOS_OBJECTS_H
#define MS03_RTOS_OBJECTS_H

/*
 * ============================================================================
 * MS_03_Team_49 — SHARED FreeRTOS OBJECTS (Owner: Member 6)
 * ============================================================================
 * Single place where every queue, mutex, event group and software timer of
 * the Pico firmware is declared, sized and created. Tasks (M5, M7) only
 * #include this header and use the handles — they never create objects.
 *
 *   main.c (M7):   rtos_objects_init() BEFORE creating tasks, check it is true.
 *
 * Data flow (Contract C types from app/sm_types.h):
 *
 *   sensor_task  --sys_event_t-->  xEventQueue  --> supervisor_task
 *   comm_task    --sys_event_t-->  xEventQueue
 *   motor_task   --sys_event_t-->  xEventQueue
 *   timer daemon --sys_event_t-->  xEventQueue   (EV_TIMER_* callbacks below)
 *
 *   supervisor --motor_cmd_t-->    xMotorQueue     --> motor_task
 *   supervisor --feedback_cmd_t--> xFeedbackQueue  --> feedback_task
 *   supervisor --display_msg_t-->  xDisplayMailbox --> display_task (len-1, overwrite)
 *   supervisor --tx_msg_t-->       xTxQueue        --> comm_task
 *
 *   xSysEvents bits: BIT_ORB_ACTIVE   (sensor sets/clears level of the orb)
 *                    BIT_MOTION_ABORT — "stop the step in progress NOW":
 *                      SET   by sensor_task (orb lost / limit hit / reset btn)
 *                            and supervisor_task (with every MOTOR_CMD_STOP);
 *                      POLLED by motor_task every MOTOR_TICK_MS while moving;
 *                      CLEARED by motor_task when it acts on it AND at the
 *                            start of every new step (a bit raised while the
 *                            car was idle is stale and must not cancel it).
 *
 * Shared-resource rules (Tutorial 7 Appendix A9):
 *   - xI2cMutex   guards the I2C0 bus / LCD   (display_task is the only user)
 *   - xUsbTxMutex guards USB-CDC stdout       (comm_task + rtos_debug_printf)
 *   - LOCK ORDER: if both are ever needed, take xI2cMutex FIRST, then
 *     xUsbTxMutex; release in reverse order. Never block on a queue while
 *     holding a mutex.
 *   - Only ...FromISR() APIs inside ISRs (see rtos_post_event_from_isr()).
 * ============================================================================
 */

#include <stdbool.h>
#include <stdint.h>

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include "event_groups.h"
#include "timers.h"

#include "sm_types.h"

/* ---------------------------------------------------------------------------
 * Queue depths — sized for worst-case burst, see tasks/RM_ANALYSIS.md §4
 * ------------------------------------------------------------------------- */
#define EVENT_QUEUE_LEN          16u  /* 5 producers; burst = reset+orb+limit+cmd+timer */
#define MOTOR_QUEUE_LEN           4u  /* SM sends at most STOP + 1 step at a time */
#define FEEDBACK_QUEUE_LEN        8u  /* reward sequence emits ~4 cmds back-to-back */
#define TX_QUEUE_LEN             16u  /* one SM event emits up to ~4 lines (POS/STATUS/STATE/...) */
#define DISPLAY_MAILBOX_LEN       1u  /* latest-value mailbox: xQueueOverwrite only */

/* ---------------------------------------------------------------------------
 * Task timing (RM model) — priorities are PRIO_* in app/config.h (M4)
 * ------------------------------------------------------------------------- */
#define MOTOR_TICK_MS            10u  /* motor_task slice while a step is active */
#define SENSOR_PERIOD_MS         20u  /* sensor_task vTaskDelayUntil period */
#define COMM_PERIOD_MS           20u  /* comm_task vTaskDelayUntil period */
#define SUPERVISOR_TIMEOUT_MS    50u  /* supervisor xQueueReceive timeout */
#define DISPLAY_PERIOD_MS       500u  /* display_task vTaskDelayUntil period */

/* ---------------------------------------------------------------------------
 * Task stack sizes in WORDS (4 bytes each) — justified in tasks/RM_ANALYSIS.md
 * Rule of thumb (Tutorial 7): 256-512 for small tasks, >=1024 if using printf.
 * Re-check with the "STATS" output (min free words must stay > 25 % of size).
 * ------------------------------------------------------------------------- */
#define STACK_MOTOR_TASK        512u
#define STACK_SENSOR_TASK       384u
#define STACK_COMM_TASK        1024u  /* printf + line buffers + protocol_parse_line */
#define STACK_SUPERVISOR_TASK   768u  /* sm_actions_t (several tx_msg_t) lives on stack */
#define STACK_FEEDBACK_TASK     384u
#define STACK_DISPLAY_TASK      512u
#define STACK_STATS_TASK        512u  /* rtos_stats_task (measurement build only) */

/* Task names (<= configMAX_TASK_NAME_LEN-1 = 15 chars). Use these in
 * xTaskCreate() so the STATS table can map tasks to RM rows. */
#define TASK_NAME_MOTOR         "motor"
#define TASK_NAME_SENSOR        "sensor"
#define TASK_NAME_COMM          "comm"
#define TASK_NAME_SUPERVISOR    "supervisor"
#define TASK_NAME_FEEDBACK      "feedback"
#define TASK_NAME_DISPLAY       "display"
#define TASK_NAME_STATS         "stats"

/* ---------------------------------------------------------------------------
 * xSysEvents event-group bits
 * ------------------------------------------------------------------------- */
#define BIT_MOTION_ABORT        ( ( EventBits_t ) ( 1u << 0 ) ) /* set: orb lost / limit hit / reset */
#define BIT_ORB_ACTIVE          ( ( EventBits_t ) ( 1u << 1 ) ) /* level: hand is on the orb */

/* ---------------------------------------------------------------------------
 * Shared handles (created by rtos_objects_init(); never NULL afterwards)
 * ------------------------------------------------------------------------- */
extern QueueHandle_t      xEventQueue;      /* sys_event_t    -> supervisor_task */
extern QueueHandle_t      xMotorQueue;      /* motor_cmd_t    -> motor_task */
extern QueueHandle_t      xFeedbackQueue;   /* feedback_cmd_t -> feedback_task */
extern QueueHandle_t      xTxQueue;         /* tx_msg_t       -> comm_task */
extern QueueHandle_t      xDisplayMailbox;  /* display_msg_t, length 1 */

extern SemaphoreHandle_t  xI2cMutex;        /* I2C0 / LCD */
extern SemaphoreHandle_t  xUsbTxMutex;      /* USB-CDC stdout */

extern EventGroupHandle_t xSysEvents;

extern TimerHandle_t      xBuzzerTimer;     /* one-shot BUZZER_WARNING_MS -> EV_TIMER_BUZZER_DONE */
extern TimerHandle_t      xDesyncTimer;     /* one-shot DESYNC_PAUSE_MS   -> EV_TIMER_DESYNC_DONE */
extern TimerHandle_t      xServoTimer;      /* one-shot SERVO_REWARD_MS   -> EV_TIMER_SERVO_DONE */

/* ---------------------------------------------------------------------------
 * Initialisation
 * ------------------------------------------------------------------------- */
/* Create every object above. Call ONCE from main() before any xTaskCreate()
 * and before vTaskStartScheduler(). Returns false (and prints "# RTOS: ..."
 * naming the failed object) if anything could not be allocated. Safe to call
 * again: returns true without re-creating. */
bool rtos_objects_init(void);

/* ---------------------------------------------------------------------------
 * Software timers (all one-shot, all post into xEventQueue)
 * ------------------------------------------------------------------------- */
typedef enum {
    RTOS_TIMER_BUZZER = 0,   /* BUZZER_WARNING_MS -> EV_TIMER_BUZZER_DONE */
    RTOS_TIMER_DESYNC,       /* DESYNC_PAUSE_MS   -> EV_TIMER_DESYNC_DONE */
    RTOS_TIMER_SERVO,        /* SERVO_REWARD_MS   -> EV_TIMER_SERVO_DONE  */
    RTOS_TIMER_COUNT
} rtos_timer_id_t;

/* (Re)start a timer for its full period, measured from NOW. Calling it while
 * the timer is already running restarts it. Task context only. */
bool rtos_timer_start(rtos_timer_id_t id);

/* Stop a timer. Its EV_TIMER_* event will not be posted (unless it was
 * already posted just before — the state machine must ignore EV_TIMER_*
 * events that arrive in a state that is not waiting for them). */
bool rtos_timer_stop(rtos_timer_id_t id);

/* Stop all three timers (used by the reset path). */
void rtos_timers_stop_all(void);

/* ---------------------------------------------------------------------------
 * Event posting helpers (every producer should use these)
 * ------------------------------------------------------------------------- */
/* Task context. Returns false if xEventQueue stayed full for `wait` ticks
 * (the drop is counted and reported in the STATS output). */
bool rtos_post_event(const sys_event_t *ev, TickType_t wait);

/* ISR context only. Pass the woken flag to portYIELD_FROM_ISR() afterwards. */
bool rtos_post_event_from_isr(const sys_event_t *ev, BaseType_t *higher_prio_woken);

/* Overwrite the display mailbox with the newest LCD content (never blocks). */
void rtos_display_post(const display_msg_t *msg);

/* ---------------------------------------------------------------------------
 * Thread-safe USB output (guarded by xUsbTxMutex)
 * ------------------------------------------------------------------------- */
/* Write one already-formatted protocol line (must end in '\n') atomically.
 * Returns false if the mutex was not obtained within `wait` ticks. */
bool rtos_usb_write(const char *line, TickType_t wait);

/* printf-style debug log: emits "# <text>\n" atomically. The Flask bridge
 * prints '#' lines to its console and ignores them in the protocol.
 * Task context only; drops the message (never blocks > 20 ms) if the USB
 * mutex is busy. Works before the scheduler starts too. */
void rtos_debug_printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

/* ---------------------------------------------------------------------------
 * RM-proof instrumentation: WCET per job + stack high-water marks
 * ---------------------------------------------------------------------------
 * Define RTOS_STATS_ENABLE=0 for the final demo build to compile all of this
 * out (macros become no-ops, rtos_stats_task_create() does nothing).
 *
 * Usage inside a task loop (one job = one period / one handled message):
 *
 *     for (;;) {
 *         vTaskDelayUntil(&last, pdMS_TO_TICKS(SENSOR_PERIOD_MS));
 *         RTOS_JOB_BEGIN();
 *         ... work ...
 *         RTOS_JOB_END(RTOS_TASK_SENSOR);
 *     }
 *
 * Put BEGIN after the blocking call and END before the next one, so the
 * measured time is execution (plus preemption by higher-priority tasks, which
 * makes it a safe over-estimate of e_i).
 * ------------------------------------------------------------------------- */
#ifndef RTOS_STATS_ENABLE
#define RTOS_STATS_ENABLE        1
#endif
#define RTOS_STATS_PERIOD_MS  5000u   /* stats table print interval */

typedef enum {
    RTOS_TASK_MOTOR = 0,
    RTOS_TASK_SENSOR,
    RTOS_TASK_COMM,
    RTOS_TASK_SUPERVISOR,
    RTOS_TASK_FEEDBACK,
    RTOS_TASK_DISPLAY,
    RTOS_TASK_COUNT
} rtos_task_id_t;

typedef struct {
    uint32_t wcet_us;    /* longest job seen */
    uint32_t last_us;    /* most recent job */
    uint32_t jobs;       /* number of jobs measured */
    uint64_t total_us;   /* sum, for the average */
} rtos_job_stats_t;

/* 1 MHz counter used by FreeRTOS run-time stats (configGENERATE_RUN_TIME_STATS). */
unsigned long rtos_runtime_counter_us(void);

#if RTOS_STATS_ENABLE
uint32_t rtos_job_begin(void);
void     rtos_job_end(rtos_task_id_t id, uint32_t start_us);
#define RTOS_JOB_BEGIN()       const uint32_t rtos_job_t0_ = rtos_job_begin()
#define RTOS_JOB_END(task_id)  rtos_job_end((task_id), rtos_job_t0_)
#else
#define RTOS_JOB_BEGIN()       do { } while (0)
#define RTOS_JOB_END(task_id)  do { (void)(task_id); } while (0)
#endif

/* Copy one task's job statistics (consistent snapshot). */
bool rtos_job_stats_get(rtos_task_id_t id, rtos_job_stats_t *out);

/* Clear all job statistics (e.g. after start-up transients). */
void rtos_job_stats_reset(void);

/* Print one stats table now: per task priority, stack high-water mark (free
 * words never used), CPU %, WCET/avg; plus heap and dropped-event counters.
 * Task context only. */
void rtos_stats_print(void);

/* Create the low-priority (prio 1) task that calls rtos_stats_print() every
 * RTOS_STATS_PERIOD_MS. Call from main() after rtos_objects_init(). Returns
 * true if created (or if stats are compiled out). */
bool rtos_stats_task_create(void);

#endif /* MS03_RTOS_OBJECTS_H */
