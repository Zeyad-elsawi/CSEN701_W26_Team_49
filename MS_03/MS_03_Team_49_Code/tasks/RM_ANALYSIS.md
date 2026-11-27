# RTOS Scheduling Justification — Rate Monotonic & Stack Sizes (Member 6)

MS_03 §1.d asks us to *"assign task priorities, periods, and stack sizes with justification"*.
This document is that justification. It uses Tutorial 7's notation: `Tᵢ = (pᵢ, eᵢ)`, deadline = period.

> **Status:** the tables below use **design estimates**. After the full firmware runs on the
> Pico, replace them with **measured** values (§6) by running
> `python tasks/rm_analysis.py --log serial.txt` and pasting its output into §3 and §5.

## 1. Scheduling model

| Setting | Value | Why |
|---|---|---|
| Cores | `configNUMBER_OF_CORES = 1` | RM theory (Tutorial 7) assumes one CPU |
| Policy | Preemptive, fixed priority (`configUSE_PREEMPTION = 1`) | RM is a static-priority policy |
| Tick | `configTICK_RATE_HZ = 1000` (1 ms) | Smallest period (10 ms) = 10 ticks: enough resolution |
| Priority order | **larger number = higher priority** (FreeRTOS) | Tutorial 7 A9 pitfall |
| Periodic waits | `vTaskDelayUntil` | No drift, no busy-waiting |
| Event waits | `xQueueReceive` / event group | Tasks block, they never poll in a loop |
| Shared devices | Mutex with priority inheritance | Bounds blocking time `Bᵢ` to one critical section |

## 2. Priority assignment (RM: shorter period ⇒ higher priority)

| Prio | Task | Owner | pᵢ | How it waits | Why this period |
|---:|---|---|---:|---|---|
| 7 | Timer daemon (`Tmr Svc`) | M6 | ≥ 1000 ms | Kernel timer list | Fastest timer is the 1 s desync pause. Its callbacks only post one event, so running them at the top costs ~50 µs |
| 6 | `motor_task` | M7 | 10 ms | `xMotorQueue`, then 10 ms slices | **Safety:** an orb-lost, limit-hit or reset abort (`BIT_MOTION_ABORT`) must stop the wheels within 10 ms |
| 5 | `sensor_task` | M5 | 20 ms | `vTaskDelayUntil` | The drivers debounce over 2 samples, so an edge is confirmed in 40 ms, well below human reaction time (~150 ms) |
| 4 | `comm_task` | M7 | 20 ms | `vTaskDelayUntil` | At 115200 baud ≈ 11.5 B/ms, at most 230 B arrive per poll, far below the USB FIFO size. Web UI latency stays < 20 ms |
| 3 | `supervisor_task` | M7 | sporadic, ≥ 20 ms assumed | `xEventQueue` (50 ms timeout) | Its events come from 20 ms producers. Assuming one release every 20 ms is pessimistic |
| 2 | `feedback_task` | M5 | sporadic, ≥ 50 ms | `xFeedbackQueue` | Commands follow orb edges (≥ 40 ms debounce) or reward steps (seconds apart) |
| 1 | `display_task` | M5 | 500 ms | `vTaskDelayUntil` | People read an LCD at about 2 Hz. It is also the longest job (I²C), so it gets the lowest priority |
| 1 | `stats` (measurement only) | M6 | 5000 ms | `vTaskDelayUntil` | Reporting only. Compiled out with `RTOS_STATS_ENABLE=0` |
| 0 | Idle | kernel | — | — | — |

Priorities live in `app/config.h` (`PRIO_*`, owned by M4). Periods, stack sizes and queue depths
live in `tasks/rtos_objects.h` (owned by M6).

**Why the supervisor sits below comm/sensor even though they share a 20 ms model:** with equal
periods RM allows any order. Putting producers above the consumer means every event of a
20 ms cycle is already queued when the supervisor runs, so all of them are handled in one batch.

## 3. Schedulability (design estimates)

**Blocking `Bᵢ`:** any task may call `rtos_debug_printf()`, which holds `xUsbTxMutex` while it writes
one line of at most 96 characters into the USB CDC FIFO (≤ 1 ms). Priority inheritance limits a task
to being blocked by **one** such critical section, so `Bᵢ = 1 ms`. `xI2cMutex` is used only by
`display_task`, so it adds no blocking to other tasks.

### RM task set

| Task | Prio | Type | pᵢ (ms) | eᵢ (ms) | Bᵢ (ms) | eᵢ/pᵢ |
|---|---:|---|---:|---:|---:|---:|
| `Tmr Svc` | 7 | sporadic | 1000 | 0.05 | 0 | 0.0001 |
| `motor` | 6 | periodic while moving | 10 | 1 | 1 | 0.1000 |
| `sensor` | 5 | periodic | 20 | 1 | 1 | 0.0500 |
| `comm` | 4 | periodic | 20 | 2 | 1 | 0.1000 |
| `supervisor` | 3 | sporadic | 20 | 2 | 1 | 0.1000 |
| `feedback` | 2 | sporadic | 50 | 0.5 | 1 | 0.0100 |
| `display` | 1 | periodic | 500 | 44 | 1 | 0.0880 |
| `stats` | 1 | periodic (measurement build only) | 5000 | 5 | 0 | 0.0010 |

The `display` estimate is conservative: 2 changed rows × 22 ms of I²C, all counted as CPU time even
though part of it is spent waiting on the bus.

### Test 1 — Utilization bound
U = Σ eᵢ/pᵢ = **0.4490** ≤ n(2^{1/n} − 1) = **0.7241** for n = 8 ⇒ **schedulable**.

### Test 2 — Time-demand analysis (with blocking)
`wᵢ(t) = eᵢ + Bᵢ + Σ_{k higher or equal prio} ⌈t/pₖ⌉·eₖ`. Equal-priority tasks (display/stats)
count each other as interference, because FreeRTOS time-slices them.

| Task | First critical instant t with wᵢ(t) ≤ t | wᵢ(t) | Exact Rᵢ (ms) | Deadline pᵢ | Result |
|---|---:|---:|---:|---:|---|
| `Tmr Svc` | 1000 | 0.05 | 0.05 | 1000 | schedulable |
| `motor` | 10 | 2.05 | 2.05 | 10 | schedulable |
| `sensor` | 10 | 3.05 | 3.05 | 20 | schedulable |
| `comm` | 10 | 5.05 | 5.05 | 20 | schedulable |
| `supervisor` | 10 | 7.05 | 7.05 | 20 | schedulable |
| `feedback` | 10 | 7.55 | 7.55 | 50 | schedulable |
| `display` | 80 | 79.05 | 79.05 | 500 | schedulable |
| `stats` | 80 | 78.05 | 78.05 | 5000 | schedulable |

**Verdict:** every task meets its deadline under RM, with at least 2.8× slack even for the tightest
task (`supervisor`: R = 7.05 ms against p = 20 ms).

Kernel overhead (1 kHz tick ISR plus context switches, roughly 1–2 % on a 150 MHz M33) is covered
by the slack: U would have to rise from 0.45 to 0.72 before Test 1 stops being sufficient.

## 4. Queues, timers & synchronisation objects

| Object | Type | Depth × item | Why this size |
|---|---|---|---|
| `xEventQueue` | queue | 16 × `sys_event_t` | Five producers. Worst burst = reset + orb + limit + 2 commands + timer + step-done ≈ 7. The 2× margin covers one missed supervisor cycle |
| `xMotorQueue` | queue | 4 × `motor_cmd_t` | The state machine never has more than STOP + 1 step outstanding |
| `xFeedbackQueue` | queue | 8 × `feedback_cmd_t` | The reward sequence emits about 4 commands back-to-back |
| `xTxQueue` | queue | 16 × `tx_msg_t` (64 B) | One event emits up to ~4 lines (`POS`, `STATUS`, `STATE`, …). 1 KB of RAM |
| `xDisplayMailbox` | queue len 1 | `display_msg_t` | Latest-value mailbox: `xQueueOverwrite` never blocks, and old LCD text is worthless |
| `xI2cMutex` | mutex | — | I²C0/LCD. Only `display_task` uses it today; it guards future users |
| `xUsbTxMutex` | mutex | — | USB stdout is shared by `comm_task` and every `rtos_debug_printf` caller, so lines never interleave |
| `xSysEvents` | event group | `BIT_MOTION_ABORT`, `BIT_ORB_ACTIVE` | Lets `motor_task` see an abort in ≤ 10 ms without waiting for the supervisor |
| `xBuzzerTimer` / `xDesyncTimer` / `xServoTimer` | one-shot timers | 3000 / 1000 / 2000 ms | Timed phases without `sleep_ms()`. Each posts an `EV_TIMER_*` event |

**No lost timer events:** if `xEventQueue` is full when a timer fires, the callback does not drop the
event. It re-arms itself to retry every 10 ms (counted as `tmr_retry` in STATS). Losing
`EV_TIMER_DESYNC_DONE` would otherwise freeze the game in the desync pause. This behaviour is
verified by the PC test (`tasks/test_host`, check [3]).

**Mutex lock order:** `xI2cMutex` → `xUsbTxMutex`. No task blocks on a queue while it holds a mutex.

## 5. Stack sizes (words of 4 bytes)

Method: count the largest stack frame each task can reach (locals + deepest library call), add the
saved context (the RP2350 FPU context is ≤ 66 words), then round up with at least a 2× margin. The
rule from Tutorial 7 is 256–512 words for small tasks and 1024 for a task that calls `printf`.
Measurement: `uxTaskGetStackHighWaterMark()` reported in the `free_wds` column of `# STATS`. The
target is **≥ 25 % of the stack never used**.

| Task | Allocated | Justification |
|---|---:|---|
| `Tmr Svc` | 512 | Callbacks only build a `sys_event_t` (12 B) and post it. 512 w covers the FPU context plus margin |
| `motor` | 512 | `motor_cmd_t` + `car_drive()`/`car_stop()` + optional `rtos_debug_printf` (vsnprintf ~0.5 KB) |
| `sensor` | 384 | 3 `*_sample()` calls + one `sys_event_t` on the stack. No `printf` in the hot path |
| `comm` | 1024 | `printf`/`fputs` to USB CDC + 64 B RX line + 64 B `tx_msg_t` + `protocol_parse_line`. Tutorial 7: 1024 for printf |
| `supervisor` | 768 | `sm_actions_t` (~0.3 KB: motor + feedback + display + several `tx_msg_t`) + `snprintf` in `protocol_fmt_*` |
| `feedback` | 384 | `feedback_cmd_t` (8 B) + GPIO/PWM writes only |
| `display` | 512 | `display_msg_t` (34 B) + `lcd_update_line()` + `i2c_write_timeout_us` frames |
| `stats` | 512 | The `uxTaskGetSystemState` array is heap-allocated. The vsnprintf line buffer is static |
| Idle | 256 | `configMINIMAL_STACK_SIZE`; no idle hook |
| `boot` (transient) | 512 | Runs `cyw43_arch_init()` once after the scheduler starts, then `vTaskDelete`s itself. Its stack goes back to the heap, so it is not part of the RM task set |

Total: 4864 words = 19.0 KB. With TCBs, queues (~2.5 KB) and timers this is about 23 KB, which fits
comfortably in `configTOTAL_HEAP_SIZE` = 64 KB. STATS prints `heap_min` (the lowest free heap ever)
to prove it.

Safety net: `configCHECK_FOR_STACK_OVERFLOW = 2` + `vApplicationStackOverflowHook()` and
`configUSE_MALLOC_FAILED_HOOK = 1`. On either fault the firmware **fails safe**: interrupts off, motors
stopped, buzzer off, RGB **magenta** (a colour the game never uses), then it halts. The task name is
kept in `g_rtos_fault_task` for the debugger.

## 6. How to replace the estimates with measurements (Day 4)

1. In each task loop, wrap one job (M5/M7 add two lines):
   ```c
   vTaskDelayUntil(&last, pdMS_TO_TICKS(SENSOR_PERIOD_MS));
   RTOS_JOB_BEGIN();
   /* ... the work ... */
   RTOS_JOB_END(RTOS_TASK_SENSOR);
   ```
2. In `main.c` (M7), after `rtos_objects_init()`, call `rtos_stats_task_create()`.
3. Flash, open the serial monitor and **save the output** to `serial.txt`. Play every phase: wrong
   code, unlock, orb off/on, moves, desync, marker lost, win, reset. Every 5 s the firmware prints:
   ```
   # STATS t=60s heap_free=40312 heap_min=39880 ev_drop=0 tmr_retry=0 dbg_drop=0
   # task        P free_wds   cpu%   wcet_us   avg_us    jobs
   # motor       6      380    1.2       180       60     500
   ...
   ```
4. Run `python tasks/rm_analysis.py --log serial.txt` and paste the tables into §3 and §5.
5. For the final demo build, add `RTOS_STATS_ENABLE=0` to the compile definitions.

The measured WCET includes preemption by higher-priority tasks, so it over-estimates eᵢ. That keeps
the analysis safe.

**What counts as one job** (already instrumented in every task):

| Task | One job = | Note |
|---|---|---|
| `motor` | one CPU burst between 10 ms waits: step start, **each** poll slice, step finish | Not the whole 600 ms step, which is mostly `vTaskDelay`. This matches the p = 10 ms model |
| `sensor`, `comm`, `display` | one period after `vTaskDelayUntil` | `display` includes the LCD re-detect every 5 s, but only when the LCD is unplugged. That path waits inside `lcd_init()`, which inflates the measured WCET (still safe) |
| `supervisor` | one event: `sm_handle_event` + dispatch | |
| `feedback` | one `feedback_cmd_t` | |

## 7. Integration verification (all members merged)

`tasks/test_host/run_test_integration.ps1` runs the **real** `motor`, `sensor`, `supervisor`,
`feedback` and `display` tasks, the real state machine (M4) and the real protocol (M1) on the real
kernel. Only the HAL drivers are faked, and the test plays the laptop and the player. It found one
bug in the shared `BIT_MOTION_ABORT` contract, which is now fixed:

| Symptom (before) | Cause | Fix |
|---|---|---|
| After the hand left the orb once, every later step stopped after **10 ms** | `sensor_task` sets `BIT_MOTION_ABORT` even when the car is idle, and only a *moving* `motor_task` cleared it | `motor_task` clears the bit at the **start** of every new step |
| The game could **never be won** (`ERR RETREAT_ABORTED` instead of `WIN`) | The limit switch left the bit set, which killed the reward's step back | Same fix |
| Web **RESET** mid-step stopped the car only after the step ended (≤ 600 ms) | `motor_task` reads `xMotorQueue` only between steps | `supervisor_task` raises `BIT_MOTION_ABORT` with every `MOTOR_CMD_STOP`, so the car now stops in **10 ms** |

Result after the fix: integration 33/33, `rtos_objects` 44/44, M5 tasks 43/43, protocol 103/103.
Every firmware source compiles with `-Wall -Wextra -Wshadow` and no warnings against the real
`FreeRTOSConfig.h`.
