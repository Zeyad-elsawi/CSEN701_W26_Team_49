# MS_03 Implementation Plan — Logic Grid Car (Team 49)

- **Course:** CSEN701 — Embedded Systems Architecture (GUC)
- **Team Target Finish Date:** **Saturday, 28 November 2026** *(4-day sprint: Nov 25–28; official course submission closes Dec 15)*
- **Scope of This Plan:** **100% Software & Stateflow Modeling** *(no physical/mechanical tasks included)*
- **GitHub Repo:** `Zeyad-elsawi/CSEN701_W26_Team_49`, folder `MS_03/`
- **Already Completed (Base + Contracts Ready & Verified):**
  - All 9 HAL hardware drivers in `MS_03_Team_49_Code/drivers/` are copied from MS_02, fixed (2.5 kHz valid PWM divider on GP2–GP5, confirmed Active-HIGH relay on GP21, ~9× faster non-blocking LCD with dirty cache and no HAL `printf`, non-blocking debounced sensors, RTOS-aware delays), and compile cleanly for `pico2_w`.
  - All 3 interface-only Shared Contracts are created and verified: `comms/protocol.h` (Contract A), `laptop_vision/vision_tracker.py` (Contract B), and `app/sm_types.h` (Contract C).
- **Golden Rule:** **Never edit `MS_01_Team_49/` or `MS_02_Team_49/`.** All MS_03 work happens inside `MS_03/`.

---

## 1. How Everything Connects (Big Picture)

```mermaid
flowchart LR
    subgraph Laptop ["Laptop (Python 3.12)"]
        UI["Browser UI<br/>(Member 1: laptop_web/)"]
        Flask["Flask Server + Serial Bridge<br/>(Member 1: laptop_web/)"]
        CV["OpenCV ArUco Vision<br/>(Member 2: laptop_vision/)"]
        CV -->|"Contract B: get_latest_state()"| Flask
        UI <-->|"HTTP / SSE"| Flask
    end

    subgraph Pico ["Raspberry Pi Pico 2 W (FreeRTOS, 1 Core)"]
        Comm["comm_task + protocol.c<br/>(M1 parser + M7 task)"]
        RTOS["FreeRTOS Kernel, Sync Objects & 6 Tasks<br/>(Members 5, 6 & 7: tasks/, app/main.c)"]
        SM["Pure-C Game State Machine<br/>(Member 4: app/state_machine.*, config.h)"]
        HAL["9 Fixed HAL Drivers<br/>(DONE: drivers/)"]
        Comm <-->|"Contract C: sm_types.h"| RTOS
        RTOS <-->|"Contract C: sm_types.h"| SM
        RTOS --> HAL
    end

    Flask <-->|"Contract A: USB-Serial COM5 115200 8N1<br/>ASCII lines (comms/protocol.h)"| Comm

    SF["MATLAB Stateflow Diagram<br/>(Member 3: MS_03_Team_49_Diagram.slx)"]
    SF -.->|"1-to-1 logic match"| SM
```

---

## 2. Software Team Ownership Map (Zero File Conflicts)

Because FreeRTOS bring-up + 6 tasks + synchronization is the heaviest embedded subsystem, **Members 5, 6, and 7** split the RTOS work across 3 non-overlapping filesets, while **Member 4** owns the pure-C state machine. Every file has **one single owner** so all 7 members can push to Git in parallel with zero merge conflicts:

| Member | Role | Exact Owned Files / Folders | Uses Contract |
| :--- | :--- | :--- | :--- |
| **Member 1** | **Web UI + Serial Protocol** | `MS_03_Team_49_Code/laptop_web/` (`app.py`, `serial_bridge.py`, `templates/`, `static/`)<br>`MS_03_Team_49_Code/comms/protocol.c` *(header `protocol.h` ready)* | Contract A & Contract B |
| **Member 2** | **AI Vision Script (OpenCV/ArUco)** | `MS_03_Team_49_Code/laptop_vision/calibrate.py`<br>`MS_03_Team_49_Code/laptop_vision/vision_tracker.py` *(stub ready)* | Contract B + `app/config.h` grid |
| **Member 3** | **MATLAB Stateflow Chart** | `MS_03/MS_03_Team_49_Diagram.slx` | Mirrors `app/state_machine.*` & `drivers/` |
| **Member 4** | **Embedded State Machine (Pure C)** | `MS_03_Team_49_Code/app/state_machine.h`<br>`MS_03_Team_49_Code/app/state_machine.c`<br>`MS_03_Team_49_Code/app/config.h` | Contract A & Contract C (`app/sm_types.h`) |
| **Member 5** | **RTOS Part 1 — I/O Worker Tasks** | `MS_03_Team_49_Code/tasks/sensor_task.h/.c`<br>`MS_03_Team_49_Code/tasks/feedback_task.h/.c`<br>`MS_03_Team_49_Code/tasks/display_task.h/.c` | Contract C + `rtos_objects.h` + `drivers/` |
| **Member 6** | **RTOS Part 2 — Kernel, Sync & RM Proof** | `MS_03_Team_49_Code/FreeRTOSConfig.h`<br>`MS_03_Team_49_Code/FreeRTOSConfig_examples_common.h`<br>`MS_03_Team_49_Code/tasks/rtos_objects.h/.c`<br>Rate Monotonic & stack justification table | Contract C + `FreeRTOS-Kernel` |
| **Member 7** | **RTOS Part 3 — Control/Comms Tasks & Wiring** | `MS_03_Team_49_Code/tasks/motor_task.h/.c`<br>`MS_03_Team_49_Code/tasks/comm_task.h/.c`<br>`MS_03_Team_49_Code/tasks/supervisor_task.h/.c`<br>`MS_03_Team_49_Code/app/main.c` + `CMakeLists.txt` | Contract A & C + `rtos_objects.h` + `state_machine.h` |

---

## 3. Shared Contracts (Already Stubbed in Code — Do Not Break!)

These 3 files are the glue that lets all 7 members build and test **independently**. If anyone needs to change a field or command, announce it to the team first.

### 3.1 Contract A — USB-Serial ASCII Protocol (`comms/protocol.h`, Member 1 $\leftrightarrow$ Members 4/5/6/7)
- **Transport:** USB CDC (`COM5` @ `115200` baud, 8N1), newline-terminated (`\n`), max line length `64` bytes (`PROTOCOL_MAX_LINE_LEN`).
- **Locked decisions:** Laptop hosts Flask; arrows are **car-relative**; reward = **electromagnet OFF (Active-HIGH `GP21=LOW`) + servo 90° for 2 s + 1 step back**; reset is **software state reset** (stops motors, re-arms electromagnet, resets servo & virtual coordinates, returns UI to keypad).

**Laptop $\rightarrow$ Pico (`protocol_parse_line()` parses into `sys_event_t`):**
| Command | Parsed `sys_event_type_t` | Meaning | Example |
| :--- | :--- | :--- | :--- |
| `KEY <4digits>` | `EV_CMD_KEY` | Submit keypad code (Phase 1) | `KEY 4915` |
| `MOVE <U\|D\|L\|R>` | `EV_CMD_MOVE` | Car-relative step (`U`=fwd, `D`=back, `L`=left, `R`=right) | `MOVE U` |
| `CELL <r> <c>` | `EV_VISION_CELL` | Camera-measured cell after `STEP_DONE` (Phase 3) | `CELL 0 2` |
| `LOST` | `EV_VISION_LOST` | Camera cannot see ArUco marker (Phase 3) | `LOST` |
| `RESET` | `EV_CMD_RESET` | Web Reset button pressed | `RESET` |
| `PING` | `EV_CMD_PING` | Heartbeat / link check | `PING` |

**Pico $\rightarrow$ Laptop (`protocol_fmt_*()` formatters into `tx_msg_t.line`):**
| Message | Formatter | Meaning / Exact Web UI String |
| :--- | :--- | :--- |
| `OK KEY\n` | `protocol_fmt_key_ok()` | Phase 1 unlocked $\rightarrow$ show maze, virtual car & arrows |
| `ERR CODE_INVALID\n` | `protocol_fmt_code_invalid()` | UI shows `"CODE INVALID: ACCESS DENIED."` |
| `AUTH <0\|1>\n` | `protocol_fmt_auth()` | Capacitive orb state (`1`=Green/ready, `0`=Red + 3 s buzzer) |
| `ERR AUTH_FAILED\n` | `protocol_fmt_auth_failed()` | UI shows `"AUTHENTICATION FAILED: PLACE HAND ON ORB TO ACTIVATE."` |
| `STEP_DONE\n` | `protocol_fmt_step_done()` | Step finished; laptop queries vision tracker & sends `CELL r c` or `LOST` |
| `POS <r> <c> <h>\n` | `protocol_fmt_pos()` | Virtual car position + heading (`(0,0)`=top-left; `h`: `0=N(r-1), 1=E(c+1), 2=S(r+1), 3=W(c-1)`) |
| `STATUS <SYNCED\|DESYNC\|NOT_VISIBLE>\n` | `protocol_fmt_status()` | UI shows `"SYNCED"`, `"DESYNC DETECTED"`, or `"car NOT VISIBLE"` |
| `WIN\n` | `protocol_fmt_win()` | Verified win $\rightarrow$ UI shows `"You have successfully completed the maze!"` |
| `STATE <name>\n` | `protocol_fmt_state()` | Current state badge for UI/debugging |
| `PONG\n` / `ERR <reason>\n` | `protocol_fmt_pong()` / `protocol_fmt_err()` | Heartbeat reply / malformed-input error handling |
| `# <debug text>\n` | `printf("# ...")` under `xUsbTxMutex` | Debug log line — `serial_bridge.py` prints to terminal & ignores in protocol |

### 3.2 Contract B — AI Vision $\leftrightarrow$ Web Server (`laptop_vision/vision_tracker.py`, Member 2 $\leftrightarrow$ Member 1)
Member 2 implements `VisionTracker` in `laptop_vision/vision_tracker.py` (stub already created) so Member 1 simply imports it:
```python
tracker.get_latest_state() -> VisionState
# {
#   "visible": bool,              # True if car ArUco marker is currently tracked
#   "row": int | None,            # 0 .. MAZE_ROWS - 1
#   "col": int | None,            # 0 .. MAZE_COLS - 1
#   "heading_deg": float | None,  # 0..360 deg orientation
#   "timestamp": float            # time.monotonic()
# }
```
- On `STEP_DONE` from Pico, Member 1 reads `tracker.get_latest_state()` (debounced over `N` frames) and sends `CELL <r> <c>` or `LOST`.
- Whenever `visible` flips to `False` during gameplay, Member 1 sends `LOST` until the marker is seen again.

### 3.3 Contract C — Pico Internal Queues & Events (`app/sm_types.h`, Member 4 $\leftrightarrow$ Members 5/6/7)
All structs and enums are **already defined in `app/sm_types.h`** with **zero FreeRTOS headers** so Member 4 can write and unit-test `app/state_machine.c` standalone, while Members 5, 6 & 7 pass the exact same structs through FreeRTOS queues:

- **Input Events (`sys_event_t` via `xEventQueue` $\rightarrow$ `supervisor_task`):**
  - Sensors (`sensor_task` — M5): `EV_ORB_ON`, `EV_ORB_OFF`, `EV_LIMIT_HIT`, `EV_LIMIT_RELEASED`, `EV_RESET_PRESSED`
  - Laptop (`comm_task` — M7): `EV_CMD_KEY`, `EV_CMD_MOVE`, `EV_CMD_RESET`, `EV_CMD_PING`, `EV_VISION_CELL`, `EV_VISION_LOST`
  - Motors (`motor_task` — M7): `EV_STEP_FINISHED`, `EV_STEP_ABORTED`
  - Timers (`rtos_objects` — M6): `EV_TIMER_DESYNC_DONE`, `EV_TIMER_SERVO_DONE`, `EV_TIMER_BUZZER_DONE`
- **Output Actions (dispatched by `supervisor_task` — M7):**
  - `motor_cmd_t` $\rightarrow$ `xMotorQueue` $\rightarrow$ `motor_task` (M7): `MOTOR_CMD_STOP`, `FWD_STEP`, `BACK_STEP`, `PIVOT_LEFT`, `PIVOT_RIGHT`
  - `feedback_cmd_t` $\rightarrow$ `xFeedbackQueue` $\rightarrow$ `feedback_task` (M5): RGB color, buzzer on/off, electromagnet hold/release, servo angle
  - `display_msg_t` $\rightarrow$ `xDisplayMailbox` (len-1 `xQueueOverwrite`) $\rightarrow$ `display_task` (M5): `row0[17]`, `row1[17]`
  - `tx_msg_t` $\rightarrow$ `xTxQueue` $\rightarrow$ `comm_task` (M7): `line[64]`

---

## 4. Detailed Software Workstreams Per Member

### Member 1 — Web Interface & Communication (`laptop_web/` + `comms/protocol.c`)
**Goal:** Implement the USB-serial parser/formatters in C and the Flask browser UI + Python serial bridge.

**Tasks:**
1. **`comms/protocol.c` (C — header `comms/protocol.h` is already created!):**
   - Implement `protocol_parse_line()` and all `protocol_fmt_*()` functions; reject overlong/malformed/out-of-range inputs safely (error handling is graded in MS_03).
   - *(Note: Member 7 owns `CMakeLists.txt` and will register `comms/protocol.c` in the build.)*
2. **`laptop_web/serial_bridge.py` (Python + `pyserial`):**
   - Install `pyserial` (`pip install pyserial`).
   - Open `COM5` @ `115200` baud in a background thread; handle disconnect/reconnect cleanly without crashing Flask; ignore `# ...` debug lines in protocol parsing while printing them to console.
   - Include a **`--mock` mode** (simulated Pico + simulated `VisionTracker`) so the web UI can be tested on any laptop without hardware.
3. **`laptop_web/app.py`, `templates/index.html`, `static/app.js`, `static/style.css` (Flask):**
   - **Phase 1 screen:** Only 4-digit keypad + `START` button (maze & arrows hidden). Wrong code $\rightarrow$ `"CODE INVALID: ACCESS DENIED."`.
   - **Phase 2–4 screen:** Visual maze grid (`MAZE_COLS × MAZE_ROWS`, configurable), virtual car icon with heading arrow, 4 arrow controls (`UP`, `DOWN`, `LEFT`, `RIGHT`), `RESET` button, and real-time status banner (SSE or fast polling).
   - **Exact required UI strings (from `Project embedded.pdf`):**
     - `"CODE INVALID: ACCESS DENIED."`
     - `"AUTHENTICATION FAILED: PLACE HAND ON ORB TO ACTIVATE."`
     - `"SYNCED"` / `"DESYNC DETECTED"` / `"car NOT VISIBLE"`
     - `"You have successfully completed the maze!"`
   - Perform UI-side gating when `AUTH 0` while treating Pico as authoritative.

**Independent test:** Run `python laptop_web/app.py --mock`, test wrong code (`1111`), `4915`, orb off/on, arrows, desync, lost marker, win, and reset.

---

### Member 2 — AI Vision Script (`laptop_vision/`)
**Goal:** Implement OpenCV ArUco tracking + 4-point homography calibration outputting thread-safe `(row, col, heading_deg, visible)`.

**Tasks:**
1. **Calibration & Marker Helper (`laptop_vision/calibrate.py`):**
   - Compute 4-point perspective transform (**homography**, `cv2.getPerspectiveTransform` / `cv2.warpPerspective`) from 4 corner ArUco markers (`DICT_4X4_50` IDs `1–4`) or interactive 4-corner clicks saved to `calibration.json` (plus an optional helper flag to save printable marker PNGs).
   - Map warped `(x, y)` center of the car marker (ID `0`) to `(row, col)` matching `(0,0) = top-left` and `MAZE_COLS`, `MAZE_ROWS` in `app/config.h`.
2. **Complete `laptop_vision/vision_tracker.py` (stub is already created!):**
   - OpenCV 4.11 is installed (`cv2.aruco`).
   - **Edge-case handling (graded in MS_03):**
     - Frame debouncing (e.g., 5 consistent frames before changing reported cell).
     - Out-of-bounds rejection if marker coordinates fall outside the warped grid.
     - Marker-lost timeout (> 0.5 s undetected $\rightarrow$ `visible = False` $\rightarrow$ `"car NOT VISIBLE"`).
     - Robust lighting handling (grayscale + tuned `DetectorParameters`).
   - Keep an optional live debug window / synthetic test-image mode for testing and demo recording.

**Independent test:** Run `vision_tracker.py` against webcam or synthetic/recorded test frames verifying every cell `(r, c)`, occlusion (`visible = False`), and recovery.

---

### Member 3 — MATLAB Stateflow Chart (`MS_03_Team_49_Diagram.slx`)
**Goal:** Upgrade `MS_02_Team_49_Diagram.slx` into the complete, validated `MS_03_Team_49_Diagram.slx`.

**Tasks:**
1. Open `MS_02_Team_49/MS_02_Team_49_Diagram.slx` in MATLAB / MATLAB Online and save as `MS_03/MS_03_Team_49_Diagram.slx`.
2. **Complete all previously-empty Stateflow functions & actions (MS_03 PDF §1.c):**
   - Phase 1: `validate_code(code)` (`4915` check, `CODE INVALID`).
   - Phase 2: Orthogonal Bio-Auth monitor (`Orb_Active` $\rightarrow$ Green; `Orb_Inactive` $\rightarrow$ Red + 3 s buzzer + motion abort) + car-relative `(row, col, heading)` update.
   - Phase 3: Vision check (`SYNCED`, `DESYNC DETECTED` $\rightarrow$ snap `virtual_cell = camera_cell` + 1 s pause, `car NOT VISIBLE` $\rightarrow$ pause until visible).
   - Phase 4: Dual endgame (`limit_switch && camera_cell == END_CELL`) $\rightarrow$ `car_stop()` $\rightarrow$ RGB Blue $\rightarrow$ `electromagnet_release()` $\rightarrow$ `servo_set_angle(90)` for 2 s then `0` $\rightarrow$ 1 step back $\rightarrow$ `WIN`.
   - Reset: `car_stop()`, `electromagnet_hold()`, `servo_set_angle(0)`, reset `(row, col, heading)` to `START`, return to Keypad Lock.
3. **Align 1-to-1** with our fixed C HAL drivers (`drivers/*`) and Member 4's `app/state_machine.c`.
4. Simulate a full run in Simulink (wrong code $\rightarrow$ unlock $\rightarrow$ orb warning $\rightarrow$ move $\rightarrow$ desync $\rightarrow$ marker lost $\rightarrow$ win $\rightarrow$ reset).

---

### Member 4 — Embedded Game State Machine & Config (`app/state_machine.h/.c` + `app/config.h`)
**Goal:** Implement the complete pure-C game brain (decoupled from FreeRTOS via `app/sm_types.h`).

**Tasks:**
1. Maintain grid, timing, and priority constants in `app/config.h`.
2. Design `sm_actions_t` in `app/state_machine.h` (pure-C struct holding optional `motor_cmd_t`, `feedback_cmd_t`, `display_msg_t`, up to 2–3 `tx_msg_t` lines, and timer start/stop flags for buzzer/desync/servo).
3. Implement `sm_init()` and `sm_handle_event(const sys_event_t *ev, sm_actions_t *out)` in `app/state_machine.c`:
   - **Phase 1 (`SM_KEYPAD_LOCKED`):** Validate `EV_CMD_KEY` against `CLUE_CODE_STR` (`"4915"`); emit `OK KEY` + initial `POS` + `STATE` on match, or `ERR CODE_INVALID` on mismatch.
   - **Phase 2 (`SM_READY` / `SM_MOVING_STEP`):** Track `orb_active` orthogonally; ignore `EV_CMD_MOVE` while moving, locked, paused, or when `!orb_active` (emit `ERR AUTH_FAILED`). On `EV_ORB_OFF` **mid-step**, immediately emit `MOTOR_CMD_STOP` + Red LED + 3 s buzzer. Update car-relative `(row, col, heading)`. *(Confirm with team tonight: `LEFT`/`RIGHT` = pivot $90^\circ$ in place vs. pivot $90^\circ$ + forward 1 cell.)*
   - **Phase 3 (`SM_WAIT_VISION` / `SM_DESYNC_PAUSE` / `SM_MARKER_LOST`):** On `EV_STEP_FINISHED`, emit `STEP_DONE`. Compare `EV_VISION_CELL` against virtual `(row, col)`: emit `STATUS SYNCED`, or on mismatch snap virtual `(row, col)` to camera cell + emit `POS` + `STATUS DESYNC` + start 1 s desync timer (`EV_TIMER_DESYNC_DONE` returns to `SM_READY`). On `EV_VISION_LOST`, emit `STATUS NOT_VISIBLE` and pause until `EV_VISION_CELL` arrives.
   - **Phase 4 (`SM_REWARD_SEQUENCE` $\rightarrow$ `SM_WON`):** Enter reward **only** when both `limit_hit` AND camera cell `== (MAZE_END_ROW, MAZE_END_COL)`: stop motors $\rightarrow$ RGB Blue $\rightarrow$ `electromagnet_hold = false` (Active-HIGH `GP21=LOW`) $\rightarrow$ `servo = 90°` + 2 s timer $\rightarrow$ `servo = 0°` + `MOTOR_CMD_BACK_STEP` $\rightarrow$ emit `WIN`.
   - **Reset (`EV_RESET_PRESSED` / `EV_CMD_RESET` from any state):** Stop motors, `electromagnet_hold = true`, `servo = 0°`, clear timers, reset `(row, col, heading)` to `START`, return to `SM_KEYPAD_LOCKED`.

**Independent test:** Compile `state_machine.c` + `comms/protocol.c` with standard `gcc` on PC (zero hardware needed) and run a C unit-test feeding all Phase 1–4 + edge-case events.

---

### Members 5, 6 & 7 — FreeRTOS Scheduling, Tasks & System Integration (`tasks/`, `FreeRTOSConfig*.h`, `app/main.c`, `CMakeLists.txt`)
**Goal:** Bring up single-core FreeRTOS on Pico 2 W and split the 6 tasks, RTOS primitives, and Rate Monotonic analysis cleanly across 3 members with **zero overlapping files** (Tutorial 7 + MS_03 PDF §1.d).

#### Member 6 — RTOS Part 2: Kernel Bring-Up, Sync Objects & RM Proof (`FreeRTOSConfig*.h` + `tasks/rtos_objects.h/.c`)
1. Clone `FreeRTOS-Kernel` (with RP2350 `RP2350_ARM_NTZ` port) to `C:\VSARM\sdk\pico\FreeRTOS-Kernel` and verify `USE_FREERTOS=1` compiles cleanly via `MS_03/build.ps1`.
2. Finalize `FreeRTOSConfig.h` / `FreeRTOSConfig_examples_common.h`:
   - `configNUMBER_OF_CORES = 1` (Tutorial 7 single-core RM model)
   - `configTICK_RATE_HZ = 1000`, `configUSE_PREEMPTION = 1`, `configUSE_MUTEXES = 1`, `configUSE_TIMERS = 1`
   - `configCHECK_FOR_STACK_OVERFLOW = 2` + implement `vApplicationStackOverflowHook()`
3. Implement `tasks/rtos_objects.h` & `tasks/rtos_objects.c` **(deliver header + `.c` on Day 1/early Day 2 so M5 & M7 include it):**
   - Create & verify (`!= NULL`) queues (`xEventQueue`, `xMotorQueue`, `xFeedbackQueue`, `xTxQueue`), length-1 mailbox (`xDisplayMailbox` for `xQueueOverwrite`), mutexes (`xI2cMutex`, `xUsbTxMutex`), event group (`xSysEvents`: `BIT_MOTION_ABORT`, `BIT_ORB_ACTIVE`), and the 3 one-shot FreeRTOS software timers (`xBuzzerTimer` 3000 ms, `xDesyncTimer` 1000 ms, `xServoTimer` 2000 ms) whose callbacks push `EV_TIMER_*` into `xEventQueue`.
   - Provide thread-safe debug print helper (`rtos_debug_printf()`) guarded by `xUsbTxMutex` emitting `# ...` lines.
4. Measure task WCETs (`e_i`) via `time_us_64()` and stack high-water marks via `uxTaskGetStackHighWaterMark()`, and write the **Rate Monotonic schedulability & stack-size justification table** (MS_03 PDF p.3).

#### Member 5 — RTOS Part 1: Input/Output Worker Tasks (`tasks/sensor_task.*`, `tasks/feedback_task.*`, `tasks/display_task.*`)
1. **`tasks/sensor_task.h/.c`** (`PRIO_SENSOR_TASK = 5`, `20 ms` `vTaskDelayUntil`, stack `384` words):
   - Poll `cap_touch_sample(CAP_TOUCH_PIN)`, `limit_switch_sample(LIMIT_SWITCH_PIN)`, and `button_sample(RESET_BUTTON_PIN)` every 20 ms (40 ms 2-sample debounce already built into fixed drivers).
   - Update `xSysEvents` (`BIT_ORB_ACTIVE`, and set `BIT_MOTION_ABORT` immediately on orb-lost, limit-hit, or reset-pressed) and post `EV_ORB_ON/OFF`, `EV_LIMIT_HIT/RELEASED`, `EV_RESET_PRESSED` to `xEventQueue`.
2. **`tasks/feedback_task.h/.c`** (`PRIO_FEEDBACK_TASK = 2`, blocks on `xFeedbackQueue`, stack `384` words):
   - Sole owner of `rgb_led_driver`, `buzzer_driver`, `electromagnet_driver` (Active-HIGH `GP21`), and `servo_driver`.
   - Applies `feedback_cmd_t` fields cleanly with zero `sleep_ms()` calls (timed 3 s buzzer and 2 s servo return are driven by M6's software timers).
3. **`tasks/display_task.h/.c`** (`PRIO_DISPLAY_TASK = 1`, `500 ms` `vTaskDelayUntil`, stack `512` words):
   - Sole owner of I2C LCD; takes `xI2cMutex`, peeks/reads latest `display_msg_t` from `xDisplayMailbox`, and calls `lcd_update_line(0, ...)` / `lcd_update_line(1, ...)` (dirty-row cache makes unchanged rows 0 ms).

#### Member 7 — RTOS Part 3: Control/Comms Tasks & System Wiring (`tasks/motor_task.*`, `tasks/comm_task.*`, `tasks/supervisor_task.*`, `app/main.c`, `CMakeLists.txt`)
1. **`tasks/motor_task.h/.c`** (`PRIO_MOTOR_TASK = 6`, blocks on `xMotorQueue`, `10 ms` tick while active, stack `512` words):
   - Sole owner of `motor_driver` (`car_drive`, `car_stop`).
   - Executes `MOTOR_CMD_FWD_STEP`, `BACK_STEP`, `PIVOT_LEFT`, `PIVOT_RIGHT` for `duration_ms` in 10 ms slices using `vTaskDelay(pdMS_TO_TICKS(10))`, checking `xEventGroupGetBits(xSysEvents) & BIT_MOTION_ABORT` every 10 ms to stop within $\le 10\text{ ms}$ and post `EV_STEP_FINISHED` or `EV_STEP_ABORTED`.
2. **`tasks/comm_task.h/.c`** (`PRIO_COMM_TASK = 4`, `20 ms` `vTaskDelayUntil`, stack `1024` words):
   - Non-blocking USB CDC RX reader (`getchar_timeout_us(0)`) assembling `\n`-terminated lines $\rightarrow$ calls Member 1's `protocol_parse_line()` $\rightarrow$ posts valid `sys_event_t` to `xEventQueue` (or queues `ERR BAD_CMD\n` on invalid input).
   - Drains `xTxQueue` and prints outgoing protocol lines under `xUsbTxMutex`.
3. **`tasks/supervisor_task.h/.c`** (`PRIO_SUPERVISOR_TASK = 3`, blocks on `xEventQueue`, stack `768` words):
   - Calls Member 4's `sm_init()` on startup and `sm_handle_event(&ev, &actions)` on every event; dispatches resulting commands to `xMotorQueue`, `xFeedbackQueue`, `xDisplayMailbox` (`xQueueOverwrite`), `xTxQueue`, and starts/stops M6's timers.
4. **`app/main.c` & `CMakeLists.txt`:**
   - Initialize HAL drivers + `rtos_objects_init()`, create all 6 tasks checking `xTaskCreate() == pdPASS`, initialize `cyw43_arch_init()` inside a task after scheduler start, call `vTaskStartScheduler()`, and register all new `.c` files in `CMakeLists.txt`.

**Tutorial 7 Appendix A9 Rules (M5, M6 & M7):** Every task blocks regularly; no unprotected shared globals; no `sleep_ms()` in tasks; fixed mutex lock order; `...FromISR` only inside ISRs.

---

## 5. 4-Day Software Sprint Schedule (Target Finish: Nov 28, 2026)

| Day | Focus | Software Member Tasks | End-of-Day Checkpoint |
| :--- | :--- | :--- | :--- |
| **Day 1 — Wed, Nov 25 (Tonight)** | **RTOS Kernel, Headers & Skeletons** | • **All:** Pull `MS_03/`, confirm `LEFT`/`RIGHT` turn rule<br>• **M6:** Clone `FreeRTOS-Kernel`, verify `USE_FREERTOS=1` build, push `tasks/rtos_objects.h/.c` so M5 & M7 can include it<br>• **M4:** Write `app/state_machine.h` (`sm_actions_t`) so M7 knows the exact call signature<br>• **M1:** Implement `comms/protocol.c` + Flask `--mock` skeleton<br>• **M2:** Start `calibrate.py` homography + marker generator<br>• **M3:** Copy `MS_02_Team_49_Diagram.slx` $\rightarrow$ `MS_03/MS_03_Team_49_Diagram.slx` and map states | `FreeRTOS-Kernel` compiles; `rtos_objects.h` & `state_machine.h` pushed; contracts frozen |
| **Day 2 — Thu, Nov 26** | **Parallel Implementation** | • **M5:** Implement `sensor_task.c`, `feedback_task.c`, `display_task.c`<br>• **M6:** Implement timer callbacks, stack-overflow hook & WCET/watermark instrumentation<br>• **M7:** Implement `motor_task.c`, `comm_task.c`, `supervisor_task.c`, `app/main.c` & `CMakeLists.txt`<br>• **M4:** Finish `app/state_machine.c` (all 4 phases + edge cases) & pass PC unit test<br>• **M1:** Finish Flask UI (exact required strings, keypad, grid, SSE) + `serial_bridge.py`<br>• **M2:** Finish `vision_tracker.py` (debouncing, bounds check, lost-marker timeout)<br>• **M3:** Fill all Stateflow functions & actions matching C code | Each module compiles & passes standalone testing (`build.ps1`, PC unit test, Flask `--mock`, OpenCV test, Simulink) |
| **Day 3 — Fri, Nov 27** | **Full Software Integration** | • **M4 + M5 + M6 + M7:** Merge Pico firmware branches (`build.ps1` clean with `-Wall -Wextra -Wshadow`) and test full protocol flow over USB-Serial (`monitor.ps1`)<br>• **M1 + M2:** Connect `vision_tracker.py` into Flask `app.py` and verify `STEP_DONE` $\rightarrow$ `CELL r c` / `LOST` handshake<br>• **M1 + M4–M7:** Connect Flask `serial_bridge.py` $\leftrightarrow$ Pico firmware (`COM5`) and test Phase 1 $\rightarrow$ Phase 4 + desync + lost-marker + reset<br>• **M3:** Sync any final state/transition refinements into `MS_03_Team_49_Diagram.slx` | End-to-end software pipeline (Browser $\leftrightarrow$ Flask/OpenCV $\leftrightarrow$ FreeRTOS Pico) verified |
| **Day 4 — Sat, Nov 28 (Target Finish)** | **RTOS Proof, Polish & Deliverables** | • **M6 (+ M5/M7):** Capture runtime WCETs & `uxTaskGetStackHighWaterMark()`, finalize Rate Monotonic justification table<br>• **M3:** Final Simulink validation run of `MS_03_Team_49_Diagram.slx`<br>• **All:** Finalize **`MS_03_Prompts.txt`**, record **`MS_03_Team_49_Video.mp4`**, verify zero-warning clean build, push final `MS_03/` | **All MS_03 software & deliverables complete by Nov 28!** |

---

## 6. Final Submission Checklist (`MS_03/` on GitHub)
- [ ] `MS_03/MS_03_Team_49_Video.mp4` — narrated video of the complete system
- [ ] `MS_03/MS_03_Team_49_Code/` — all C/C++ code, `CMakeLists.txt`, `FreeRTOSConfig*.h`, `laptop_web/`, `laptop_vision/`
- [ ] `MS_03/MS_03_Team_49_Diagram.slx` — completed & validated MATLAB Stateflow model
- [ ] `MS_03/MS_03_Prompts.txt` — concise list of prompts used (NO full chat histories)
- [ ] Repo access verified for `guc.met.csen701@gmail.com`
