#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

/*
 * ============================================================================
 * MS_03_Team_49 — FreeRTOS KERNEL CONFIGURATION (Owner: Member 6)
 * ============================================================================
 * This file holds every decision that matters for our Rate Monotonic model
 * (Tutorial 7). Generic Pico-port defaults live in
 * FreeRTOSConfig_examples_common.h and only apply when NOT set here.
 *
 *   - Single core            configNUMBER_OF_CORES = 1  (classic RM model)
 *   - 1 kHz tick             1 tick = 1 ms, so pdMS_TO_TICKS(x) == x
 *   - Preemptive, fixed prio larger number = higher priority
 *   - Stack overflow check   method 2 (canary pattern) + hook in rtos_objects.c
 *   - Malloc-failed hook     catches heap exhaustion at start-up
 *   - Run-time stats         1 us counter -> CPU-time per task for the RM proof
 *
 * Priority map (task priorities themselves are in app/config.h, owner M4):
 *   7  Timer daemon (configTIMER_TASK_PRIORITY) — callbacks only post 1 event
 *   6  motor_task       5  sensor_task       4  comm_task
 *   3  supervisor_task  2  feedback_task     1  display_task / rtos_stats_task
 *   0  Idle
 * ============================================================================
 */

/* ---------------- Scheduler ---------------- */
#ifndef configNUMBER_OF_CORES
#define configNUMBER_OF_CORES                   1
#endif
#if ( configNUMBER_OF_CORES != 1 )
#error "MS_03 Team 49 uses a single-core RM model: configNUMBER_OF_CORES must be 1"
#endif

#define configUSE_PREEMPTION                    1
#define configUSE_TIME_SLICING                  1   /* only affects equal priorities (none in our design) */
#define configTICK_RATE_HZ                      ( ( TickType_t ) 1000 )
#define configMAX_PRIORITIES                    8   /* 0 idle .. 7 timer daemon */
#define configMINIMAL_STACK_SIZE                ( configSTACK_DEPTH_TYPE ) 256  /* Idle task, words */
#define configIDLE_SHOULD_YIELD                 1
#define configUSE_IDLE_HOOK                     0
#define configUSE_TICK_HOOK                     0

/* ---------------- Synchronisation ---------------- */
#define configUSE_MUTEXES                       1   /* xI2cMutex, xUsbTxMutex (priority inheritance) */
#define configUSE_RECURSIVE_MUTEXES             0
#define configUSE_COUNTING_SEMAPHORES           1
#define configUSE_QUEUE_SETS                    0
#define configQUEUE_REGISTRY_SIZE               10  /* named queues show up in debuggers */

/* ---------------- Software timers ---------------- */
#define configUSE_TIMERS                        1   /* xBuzzerTimer, xDesyncTimer, xServoTimer */
#define configTIMER_TASK_PRIORITY               ( configMAX_PRIORITIES - 1 )
#define configTIMER_QUEUE_LENGTH                10
#define configTIMER_TASK_STACK_DEPTH            512  /* words; callbacks only do one xQueueSend */

/* ---------------- Memory ---------------- */
#define configSUPPORT_DYNAMIC_ALLOCATION        1
#define configSUPPORT_STATIC_ALLOCATION         0
/* Budget (words*4): 6 app stacks 3584 w + stats 512 w + idle 256 w + timer 512 w
 * = 4864 w = 19.0 KB, + TCBs/queues/timers ~4 KB -> ~23 KB. 64 KB leaves >2.5x
 * margin; rtos_stats prints xPortGetMinimumEverFreeHeapSize() to confirm. */
#define configTOTAL_HEAP_SIZE                   ( 64 * 1024 )
#define configAPPLICATION_ALLOCATED_HEAP        0

/* ---------------- Debug / safety hooks (implemented in tasks/rtos_objects.c) ---------------- */
#define configCHECK_FOR_STACK_OVERFLOW          2
#define configUSE_MALLOC_FAILED_HOOK            1

/* ---------------- Run-time stats for WCET / CPU-utilisation proof ---------------- */
#define configUSE_TRACE_FACILITY                1   /* uxTaskGetSystemState() */
#define configUSE_STATS_FORMATTING_FUNCTIONS    0   /* we format our own compact table */
#define configGENERATE_RUN_TIME_STATS           1
#ifndef __ASSEMBLER__
/* 1 MHz free-running counter (implemented in rtos_objects.c via time_us_32()).
 * 32-bit wraps after ~71 min, far longer than any demo run. */
extern unsigned long rtos_runtime_counter_us( void );
#endif
#define portCONFIGURE_TIMER_FOR_RUN_TIME_STATS()    /* Pico timer is always running */
#define portGET_RUN_TIME_COUNTER_VALUE()            rtos_runtime_counter_us()

/* ---------------- API inclusion ---------------- */
#define INCLUDE_vTaskDelayUntil                 1   /* periodic tasks (sensor, comm, display) */
#define INCLUDE_vTaskDelay                      1
#define INCLUDE_uxTaskGetStackHighWaterMark     1   /* stack justification */
#define INCLUDE_xTaskGetSchedulerState          1   /* RTOS-aware delays in drivers/ */
#define INCLUDE_xTimerPendFunctionCall          1   /* required by RP2350 port xEventGroupSetBitsFromISR */
#define INCLUDE_xEventGroupSetBitFromISR        1

/* Remaining port defaults (Pico interop, RP2350 interrupt priorities, ...) */
#include "FreeRTOSConfig_examples_common.h"

#endif /* FREERTOS_CONFIG_H */
