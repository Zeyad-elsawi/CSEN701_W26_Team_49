/*
 * Derived from pico-examples/freertos/FreeRTOSConfig_examples_common.h
 * (FreeRTOS V202111.00, Copyright (C) 2020 Amazon.com, Inc. — MIT licence).
 *
 * MS_03 Team 49 (Owner: Member 6):
 *   Every setting below is an #ifndef FALLBACK. Project decisions are made in
 *   FreeRTOSConfig.h, which is processed first, so nothing here can silently
 *   override them. This file only supplies Pico/RP2350 port requirements and
 *   safe defaults for anything FreeRTOSConfig.h does not mention.
 */

#ifndef FREERTOS_CONFIG_EXAMPLES_COMMON_H
#define FREERTOS_CONFIG_EXAMPLES_COMMON_H

/* ---------------- Scheduler defaults ---------------- */
#ifndef configUSE_PREEMPTION
#define configUSE_PREEMPTION                    1
#endif
#ifndef configUSE_TICKLESS_IDLE
#define configUSE_TICKLESS_IDLE                 0
#endif
#ifndef configUSE_IDLE_HOOK
#define configUSE_IDLE_HOOK                     0
#endif
#ifndef configUSE_TICK_HOOK
#define configUSE_TICK_HOOK                     0
#endif
#ifndef configTICK_RATE_HZ
#define configTICK_RATE_HZ                      ( ( TickType_t ) 1000 )
#endif
#ifndef configMAX_PRIORITIES
#define configMAX_PRIORITIES                    8
#endif
#ifndef configMINIMAL_STACK_SIZE
#define configMINIMAL_STACK_SIZE                ( configSTACK_DEPTH_TYPE ) 256
#endif
#ifndef configUSE_16_BIT_TICKS
#define configUSE_16_BIT_TICKS                  0
#endif
#ifndef configIDLE_SHOULD_YIELD
#define configIDLE_SHOULD_YIELD                 1
#endif
#ifndef configUSE_TIME_SLICING
#define configUSE_TIME_SLICING                  1
#endif

/* ---------------- Synchronisation defaults ---------------- */
#ifndef configUSE_MUTEXES
#define configUSE_MUTEXES                       1
#endif
#ifndef configUSE_RECURSIVE_MUTEXES
#define configUSE_RECURSIVE_MUTEXES             0
#endif
#ifndef configUSE_APPLICATION_TASK_TAG
#define configUSE_APPLICATION_TASK_TAG          0
#endif
#ifndef configUSE_COUNTING_SEMAPHORES
#define configUSE_COUNTING_SEMAPHORES           1
#endif
#ifndef configQUEUE_REGISTRY_SIZE
#define configQUEUE_REGISTRY_SIZE               8
#endif
#ifndef configUSE_QUEUE_SETS
#define configUSE_QUEUE_SETS                    0
#endif
#ifndef configUSE_NEWLIB_REENTRANT
#define configUSE_NEWLIB_REENTRANT              0
#endif
#ifndef configENABLE_BACKWARD_COMPATIBILITY
#define configENABLE_BACKWARD_COMPATIBILITY     1
#endif
#ifndef configNUM_THREAD_LOCAL_STORAGE_POINTERS
#define configNUM_THREAD_LOCAL_STORAGE_POINTERS 5
#endif

/* ---------------- System types ---------------- */
#ifndef configSTACK_DEPTH_TYPE
#define configSTACK_DEPTH_TYPE                  uint32_t
#endif
#ifndef configMESSAGE_BUFFER_LENGTH_TYPE
#define configMESSAGE_BUFFER_LENGTH_TYPE        size_t
#endif

/* ---------------- Memory defaults ---------------- */
#ifndef configSUPPORT_STATIC_ALLOCATION
#define configSUPPORT_STATIC_ALLOCATION         0
#endif
#ifndef configSUPPORT_DYNAMIC_ALLOCATION
#define configSUPPORT_DYNAMIC_ALLOCATION        1
#endif
#ifndef configTOTAL_HEAP_SIZE
#define configTOTAL_HEAP_SIZE                   ( 64 * 1024 )
#endif
#ifndef configAPPLICATION_ALLOCATED_HEAP
#define configAPPLICATION_ALLOCATED_HEAP        0
#endif

/* ---------------- Hooks ---------------- */
#ifndef configCHECK_FOR_STACK_OVERFLOW
#define configCHECK_FOR_STACK_OVERFLOW          2
#endif
#ifndef configUSE_MALLOC_FAILED_HOOK
#define configUSE_MALLOC_FAILED_HOOK            1
#endif
#ifndef configUSE_DAEMON_TASK_STARTUP_HOOK
#define configUSE_DAEMON_TASK_STARTUP_HOOK      0
#endif

/* ---------------- Stats ---------------- */
#ifndef configGENERATE_RUN_TIME_STATS
#define configGENERATE_RUN_TIME_STATS           0
#endif
#ifndef configUSE_TRACE_FACILITY
#define configUSE_TRACE_FACILITY                1
#endif
#ifndef configUSE_STATS_FORMATTING_FUNCTIONS
#define configUSE_STATS_FORMATTING_FUNCTIONS    0
#endif

/* ---------------- Co-routines (unused) ---------------- */
#define configUSE_CO_ROUTINES                   0
#define configMAX_CO_ROUTINE_PRIORITIES         1

/* ---------------- Software timers ---------------- */
#ifndef configUSE_TIMERS
#define configUSE_TIMERS                        1
#endif
#ifndef configTIMER_TASK_PRIORITY
#define configTIMER_TASK_PRIORITY               ( configMAX_PRIORITIES - 1 )
#endif
#ifndef configTIMER_QUEUE_LENGTH
#define configTIMER_QUEUE_LENGTH                10
#endif
#ifndef configTIMER_TASK_STACK_DEPTH
#define configTIMER_TASK_STACK_DEPTH            512
#endif

/* ---------------- RP2xxx SMP-port knobs ----------------
 * The RP2350 port always defines FREE_RTOS_KERNEL_SMP=1; with
 * configNUMBER_OF_CORES == 1 (forced in FreeRTOSConfig.h) the kernel still uses
 * its single-core scheduler. */
#if FREE_RTOS_KERNEL_SMP
#ifndef configNUMBER_OF_CORES
#define configNUMBER_OF_CORES                   1
#endif
#define configNUM_CORES                         configNUMBER_OF_CORES
#define configTICK_CORE                         0
#define configRUN_MULTIPLE_PRIORITIES           0
#if configNUMBER_OF_CORES > 1
#define configUSE_CORE_AFFINITY                 1
#endif
#define configUSE_PASSIVE_IDLE_HOOK             0
#endif

/* ---------------- Pico SDK interop ----------------
 * SYNC: SDK mutexes/semaphores block the calling task instead of spinning.
 * TIME: sleep_ms()/busy waits inside drivers yield via vTaskDelay(). */
#ifndef configSUPPORT_PICO_SYNC_INTEROP
#define configSUPPORT_PICO_SYNC_INTEROP         1
#endif
#ifndef configSUPPORT_PICO_TIME_INTEROP
#define configSUPPORT_PICO_TIME_INTEROP         1
#endif

#ifndef configASSERT
#include <assert.h>
/* Trap configuration/usage errors during development (prints file:line, halts). */
#define configASSERT(x)                         assert(x)
#endif

/* ---------------- Optional API functions ---------------- */
#ifndef INCLUDE_vTaskPrioritySet
#define INCLUDE_vTaskPrioritySet                1
#endif
#ifndef INCLUDE_uxTaskPriorityGet
#define INCLUDE_uxTaskPriorityGet               1
#endif
#ifndef INCLUDE_vTaskDelete
#define INCLUDE_vTaskDelete                     1
#endif
#ifndef INCLUDE_vTaskSuspend
#define INCLUDE_vTaskSuspend                    1   /* portMAX_DELAY = block forever */
#endif
#ifndef INCLUDE_vTaskDelayUntil
#define INCLUDE_vTaskDelayUntil                 1
#endif
#ifndef INCLUDE_vTaskDelay
#define INCLUDE_vTaskDelay                      1
#endif
#ifndef INCLUDE_xTaskGetSchedulerState
#define INCLUDE_xTaskGetSchedulerState          1
#endif
#ifndef INCLUDE_xTaskGetCurrentTaskHandle
#define INCLUDE_xTaskGetCurrentTaskHandle       1   /* required by Pico sync interop */
#endif
#ifndef INCLUDE_uxTaskGetStackHighWaterMark
#define INCLUDE_uxTaskGetStackHighWaterMark     1
#endif
#ifndef INCLUDE_xTaskGetIdleTaskHandle
#define INCLUDE_xTaskGetIdleTaskHandle          1
#endif
#ifndef INCLUDE_eTaskGetState
#define INCLUDE_eTaskGetState                   1
#endif
#ifndef INCLUDE_xTimerPendFunctionCall
#define INCLUDE_xTimerPendFunctionCall          0
#endif
#ifndef INCLUDE_xTaskAbortDelay
#define INCLUDE_xTaskAbortDelay                 1
#endif
#ifndef INCLUDE_xTaskGetHandle
#define INCLUDE_xTaskGetHandle                  1
#endif
#ifndef INCLUDE_xTaskResumeFromISR
#define INCLUDE_xTaskResumeFromISR              1
#endif
#ifndef INCLUDE_xQueueGetMutexHolder
#define INCLUDE_xQueueGetMutexHolder            1
#endif

/* ---------------- RP2350 (Cortex-M33, non-secure, no MPU) ---------------- */
#if PICO_RP2350
#define configENABLE_MPU                        0
#define configENABLE_TRUSTZONE                  0
#define configRUN_FREERTOS_SECURE_ONLY          1
#define configENABLE_FPU                        1
/* ISRs at a numerically higher (= lower urgency) NVIC priority than this may
 * call ...FromISR() APIs. Pico SDK default IRQ priority (0x80) satisfies this. */
#define configMAX_SYSCALL_INTERRUPT_PRIORITY    16
#endif

#endif /* FREERTOS_CONFIG_EXAMPLES_COMMON_H */
