# MS_03 Implementation Plan — Logic Grid Car (Team 49)

- **Course:** CSEN701 — Embedded Systems Architecture (GUC)
- **Team Target Finish Date:** **Saturday, 28 November 2026** *(4-day sprint: Nov 25–28; official course submission closes Dec 15)*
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
        Cam["Overhead USB Webcam"]
        Cam --> CV
        CV -->|"Contract B: get_latest_state()"| Flask
        UI <-->|"HTTP / SSE"| Flask
    end

    subgraph Pico ["Raspberry Pi Pico 2 W (FreeRTOS, 1 Core)"]
        Comm["comm_task + protocol.c<br/>(Member 1 + M6/7: comms/)"]
        RTOS["6 FreeRTOS Tasks, Queues & Mutexes<br/>(Members 6 & 7: tasks/, app/main.c)"]
        SM["Game State Machine & Motion Logic<br/>(Members 4 & 5: app/state_machine.*)"]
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

## 2. Team Ownership Map (Zero File Conflicts)

Each member owns specific folders/files so all 7 members can work in parallel on Git without overwriting each other's code:

| Member(s) | Role | Owned Files / Folders | Uses Contract |
| :--- | :--- | :--- | :--- |
| **Member 1** | **Web UI + Communication** | `MS_03_Team_49_Code/laptop_web/`<br>`MS_03_Team_49_Code/comms/protocol.c` *(header `protocol.h` ready)* | Contract A & Contract B |
| **Member 2** | **AI Vision Script (ArUco)** | `MS_03_Team_49_Code/laptop_vision/` *(stub `vision_tracker.py` ready)* | Contract B + `app/config.h` grid |
| **Member 3** | **MATLAB Stateflow Chart** | `MS_03/MS_03_Team_49_Diagram.slx` | Mirrors `app/state_machine.*` & `drivers/` |
| **Members 4 & 5** | **State Machine + Motion Calibration** | `MS_03_Team_49_Code/app/state_machine.h/.c`<br>`MS_03_Team_49_Code/app/config.h`<br>Physical car calibration & maze station | Contract A & Contract C (`app/sm_types.h`) |
| **Members 6 & 7** | **FreeRTOS Scheduling & Integration** | `MS_03_Team_49_Code/tasks/`<br>`MS_03_Team_49_Code/app/main.c`<br>`FreeRTOSConfig.h` + `CMakeLists.txt` | Contract C (`app/sm_types.h`) + `FreeRTOS-Kernel` |

---

## 3. Shared Contracts (Already Stubbed in Code — Do Not Break!)

These 3 files are the glue that lets all 7 members build and test **independently**. If anyone needs to change a field or command, announce it to the team first.

### 3.1 Contract A — USB-Serial ASCII Protocol (`comms/protocol.h`, Member 1 $\leftrightarrow$ Members 4/5/6/7)
- **Transport:** USB CDC (`COM5` @ `115200` baud, 8N1), newline-terminated (`\n`), max line length `64` bytes (`PROTOCOL_MAX_LINE_LEN`).
- **Locked decisions:** Laptop hosts Flask; arrows are **car-relative**; reward = **electromagnet OFF (Active-HIGH `GP21=LOW`) + servo 90° for 2 s + 1 step back**; reset is **manual return to START** (firmware resets state & re-arms electromagnet).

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
| `STEP_DONE\n` | `protocol_fmt_step_done()` | Physical step finished; laptop queries camera & sends `CELL r c` or `LOST` |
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

### 3.3 Contract C — Pico Internal Queues & Events (`app/sm_types.h`, Members 4/5 $\leftrightarrow$ Members 6/7)
All structs and enums are **already defined in `app/sm_types.h`** with **zero FreeRTOS headers** so Member 4 can write and unit-test `app/state_machine.c` standalone, while Members 6 & 7 pass the exact same structs through FreeRTOS queues:

- **Input Events (`sys_event_t` via `xEventQueue` $\rightarrow$ `supervisor_task`):**
  - Sensors (`sensor_task`): `EV_ORB_ON`, `EV_ORB_OFF`, `EV_LIMIT_HIT`, `EV_LIMIT_RELEASED`, `EV_RESET_PRESSED`
  - Laptop (`comm_task`): `EV_CMD_KEY`, `EV_CMD_MOVE`, `EV_CMD_RESET`, `EV_CMD_PING`, `EV_VISION_CELL`, `EV_VISION_LOST`
  - Motors (`motor_task`): `EV_STEP_FINISHED`, `EV_STEP_ABORTED`
  - Timers (FreeRTOS): `EV_TIMER_DESYNC_DONE`, `EV_TIMER_SERVO_DONE`, `EV_TIMER_BUZZER_DONE`
- **Output Actions (dispatched by `supervisor_task`):**
  - `motor_cmd_t` $\rightarrow$ `xMotorQueue` $\rightarrow$ `motor_task` (`MOTOR_CMD_STOP`, `FWD_STEP`, `BACK_STEP`, `PIVOT_LEFT`, `PIVOT_RIGHT`)
  - `feedback_cmd_t` $\rightarrow$ `xFeedbackQueue` $\rightarrow$ `feedback_task` (RGB color, buzzer on/off, electromagnet hold/release, servo angle)
  - `display_msg_t` $\rightarrow$ `xDisplayMailbox` (len-1 `xQueueOverwrite`) $\rightarrow$ `display_task` (`row0[17]`, `row1[17]`)
  - `tx_msg_t` $\rightarrow$ `xTxQueue` $\rightarrow$ `comm_task` (`line[64]`)

---

## 4. Detailed Workstreams Per Member

### Member 1 — Web Interface & Communication (`laptop_web/` + `comms/protocol.c`)
**Goal:** Implement the USB-serial parser/formatters and the browser game interface.

**Tasks:**
1. **`comms/protocol.c` (C — header `comms/protocol.h` is already created!):**
   - Implement `protocol_parse_line()` and all `protocol_fmt_*()` functions; reject overlong/malformed/out-of-range inputs safely (error handling is graded in MS_03).
   - Add `comms/protocol.c` to `CMakeLists.txt`.
2. **`laptop_web/serial_bridge.py` (Python + `pyserial`):**
   - Install `pyserial` (`pip install pyserial`).
   - Open `COM5` @ `115200` baud in a background thread; handle disconnect/reconnect cleanly without crashing Flask.
   - Include a **`--mock` mode** (simulated Pico) so the web UI can be tested on any laptop without hardware plugged in.
3. **`laptop_web/app.py`, `templates/index.html`, `static/app.js`, `static/style.css` (Flask):**
   - **Phase 1 screen:** Only 4-digit keypad + `START` button (maze & arrows hidden). Wrong code $\rightarrow$ `"CODE INVALID: ACCESS DENIED."`.
   - **Phase 2–4 screen:** Visual maze grid (`MAZE_COLS × MAZE_ROWS`, A3 configurable), virtual car icon with heading arrow, 4 arrow controls (`UP`, `DOWN`, `LEFT`, `RIGHT`), `RESET` button, and real-time status banner (SSE or fast polling).
   - **Exact required UI strings (from `Project embedded.pdf`):**
     - `"CODE INVALID: ACCESS DENIED."`
     - `"AUTHENTICATION FAILED: PLACE HAND ON ORB TO ACTIVATE."`
     - `"SYNCED"` / `"DESYNC DETECTED"` / `"car NOT VISIBLE"`
     - `"You have successfully completed the maze!"`
   - Perform UI-side gating when `AUTH 0` while treating Pico as authoritative.

**Independent test:** Run `python laptop_web/app.py --mock`, test wrong code (`1111`), `4915`, orb off/on, arrows, desync, lost marker, win, and reset.

---

### Member 2 — AI Vision Script (`laptop_vision/`)
**Goal:** Overhead USB webcam tracks an ArUco marker on the car roof and reliably outputs its maze cell `(row, col)`.

**Tasks:**
1. **Generate & Print Markers:** Generate `DICT_4X4_50` ArUco marker ID `0` for the car roof (plus optional IDs `1–4` for the 4 corners of the A3 sheet for automatic homography).
2. **Board Calibration (`laptop_vision/calibrate.py`):**
   - Compute 4-point perspective transform (**homography**, `cv2.getPerspectiveTransform` / `cv2.warpPerspective`) from the 4 corners of the A3 sheet (corner markers or saved `calibration.json`).
   - Map warped `(x, y)` center of the car marker to `(row, col)` matching `MAZE_COLS`, `MAZE_ROWS` in `app/config.h`.
3. **Complete `laptop_vision/vision_tracker.py` (stub is already created!):**
   - OpenCV 4.11 is installed (`cv2.aruco`).
   - **Edge-case handling (graded in MS_03):**
     - Frame debouncing (e.g., 5 consistent frames before changing reported cell).
     - Out-of-bounds rejection if marker falls outside the A3 grid.
     - Marker-lost timeout (> 0.5 s undetected $\rightarrow$ `visible = False` $\rightarrow$ `"car NOT VISIBLE"`).
     - Robust lighting handling (grayscale + tuned `DetectorParameters`).
   - Keep an optional live debug window (warped grid + detected `(row, col)` overlay) for demo/video.

**Independent test:** Point webcam at a printed A3 grid + ArUco marker on cardboard, move across every cell, cover marker with hand (`visible = False`), uncover (recovery).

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
3. **Align 1-to-1** with our fixed C HAL drivers (`drivers/*`) and Members 4 & 5's `app/state_machine.c`.
4. Simulate a full run in Simulink (wrong code $\rightarrow$ unlock $\rightarrow$ orb warning $\rightarrow$ move $\rightarrow$ desync $\rightarrow$ marker lost $\rightarrow$ win $\rightarrow$ reset) and capture for the demo video.

---

### Members 4 & 5 — Embedded State Machine & Motion Calibration (`app/`)
**Goal:** Implement the complete game brain in C and calibrate the physical car + maze station.

**Member 4 — Core State Machine (`app/state_machine.h` & `app/state_machine.c`):**
1. Use the existing types in `app/sm_types.h` (`game_state_t`, `sys_event_t`, `motor_cmd_t`, `feedback_cmd_t`, `display_msg_t`, `tx_msg_t`).
2. Implement `sm_init()` and `sm_handle_event(const sys_event_t *ev, sm_actions_t *out)`:
   - Ignore `MOVE` while moving, locked, paused (desync/lost), or when `orb_active == false` (emit `ERR AUTH_FAILED`).
   - On `EV_ORB_OFF` **mid-step**: immediately emit `MOTOR_CMD_STOP` + Red LED + 3 s buzzer.
   - On `EV_LIMIT_HIT`: stop motors safely; enter `SM_REWARD_SEQUENCE` **only** when camera also confirms `END` cell.
   - On verified win (`SM_REWARD_SEQUENCE`): stop motors $\rightarrow$ Blue LED $\rightarrow$ `electromagnet_release()` (Active-HIGH `GP21=LOW`) $\rightarrow$ servo `90°` for 2 s then `0°` $\rightarrow$ 1 step back $\rightarrow$ emit `WIN`.
   - On `EV_RESET_PRESSED` / `EV_CMD_RESET` (from any state): stop motors, `electromagnet_hold()`, servo `0°`, reset `(row, col, heading)` to `START`, return to `SM_KEYPAD_LOCKED`.
   - **Confirm with team tonight:** `LEFT`/`RIGHT` = *pivot $90^\circ$ in place* (recommended default) vs. *pivot $90^\circ$ + forward 1 cell*.

**Member 5 — Motion Calibration, Config & Hardware Station (`app/config.h` + Physical Car):**
1. Measure the real car chassis (`L × W` + pivot diameter) and finalize `MAZE_ROWS`, `MAZE_COLS`, `MAZE_CELL_MM`, `START`, `END`, and walls in `app/config.h` (replacing the A3 `4×2` placeholders).
2. Calibrate `DRIVE_SPEED_PWM`, left/right wheel trim (`car_drive(left, right)`), `STEP_FORWARD_MS`, `STEP_BACKWARD_MS`, and `PIVOT_90_DEG_MS` on the real surface.
3. Finalize physical mounting: overhead webcam stand, A3/maze board walls, ArUco marker flat on car roof, limit switch at `END` cell, Active-HIGH relay + 12 V solenoid + servo reward box, neat wiring & battery check.

**Independent test:** Member 4 can compile & unit-test `state_machine.c` directly on a PC (or via USB serial terminal) without camera or web UI.

---

### Members 6 & 7 — FreeRTOS Scheduling & System Integration (`tasks/` + `app/main.c` + `CMakeLists.txt`)
**Goal:** Bring up FreeRTOS on Pico 2 W and run all 6 concurrent tasks cleanly with RTOS primitives (Tutorial 7 + MS_03 PDF §1.d).

**Member 6 — FreeRTOS Bring-Up, Config & Schedulability Proof:**
1. Clone `FreeRTOS-Kernel` (with RP2350 ARM Cortex-M33 port) to `C:\VSARM\sdk\pico\FreeRTOS-Kernel`, uncomment `$env:FREERTOS_KERNEL_PATH` in `MS_03/build.ps1`, and verify `USE_FREERTOS=1` + `configNUMBER_OF_CORES=1` compiles cleanly.
2. Configure `FreeRTOSConfig.h` / `FreeRTOSConfig_examples_common.h`:
   - `configNUMBER_OF_CORES = 1` (Tutorial 7 single-core theory)
   - `configTICK_RATE_HZ = 1000`, `configUSE_PREEMPTION = 1`, `configUSE_MUTEXES = 1`, `configUSE_TIMERS = 1`
   - `configCHECK_FOR_STACK_OVERFLOW = 2` + `vApplicationStackOverflowHook()`
3. Measure actual task WCETs (`e_i`) and stack high-water marks (`uxTaskGetStackHighWaterMark()`), and document the **Rate Monotonic justification table** (priorities, periods, stack sizes, `U`, response-time check — required by MS_03 PDF p.3).

**Member 7 — Implement the 6 FreeRTOS Tasks & Sync Primitives (`tasks/` + `app/main.c`):**
Create modular task files in `MS_03_Team_49_Code/tasks/` using `app/sm_types.h`:
1. `tasks/rtos_objects.h/.c` — create & verify (`!= NULL`) queues (`xEventQueue`, `xMotorQueue`, `xFeedbackQueue`, `xTxQueue`, `xDisplayMailbox`), mutexes (`xI2cMutex`, `xUsbTxMutex`), event group (`xSysEvents`: `BIT_MOTION_ABORT`, `BIT_ORB_ACTIVE`), and software timers (3 s buzzer, 1 s desync, 2 s servo).
2. `tasks/sensor_task.c` (Prio `5`, `20 ms` `vTaskDelayUntil`, stack `384`) — calls `cap_touch_sample`, `limit_switch_sample`, `button_sample`, posts edges to `xEventQueue`.
3. `tasks/motor_task.c` (Prio `6`, blocks on `xMotorQueue` + `10 ms` tick while moving, stack `512`) — executes calibrated steps via `motor_driver` (`car_drive`/`car_stop`) and checks `BIT_MOTION_ABORT` every 10 ms.
4. `tasks/comm_task.c` (Prio `4`, `20 ms`, stack `1024`) — parses USB-serial via Member 1's `comms/protocol.c`, posts to `xEventQueue`, drains `xTxQueue` under `xUsbTxMutex`.
5. `tasks/supervisor_task.c` (Prio `3`, blocks on `xEventQueue`, stack `768`) — calls Members 4 & 5's `sm_handle_event()` and dispatches output queues.
6. `tasks/feedback_task.c` (Prio `2`, blocks on `xFeedbackQueue`, stack `384`) — sole owner of RGB LED, buzzer, Active-HIGH electromagnet relay, and servo.
7. `tasks/display_task.c` (Prio `1`, `500 ms` `vTaskDelayUntil`, stack `512`) — sole owner of I2C LCD (`xI2cMutex`), reads `xDisplayMailbox` (`xQueueOverwrite`) and calls `lcd_update_line()` (~8 ms/row).
8. Wire everything in `app/main.c` (check every `xTaskCreate() == pdPASS` $\rightarrow$ `vTaskStartScheduler()`), and list every new `.c` file in `CMakeLists.txt`.

**Tutorial 7 Appendix A9 Rules:** Every task blocks regularly; no unprotected shared globals; no `sleep_ms()` in tasks; fixed mutex lock order; `...FromISR` only inside ISRs.

---

## 5. 4-Day Sprint Schedule (Target Finish: Nov 28, 2026)

| Day | Focus | Member Tasks | End-of-Day Checkpoint |
| :--- | :--- | :--- | :--- |
| **Day 1 — Wed, Nov 25 (Tonight)** | **Setup & Kickoff** | • **All:** Pull `MS_03/` (base + fixed drivers + 3 contract files already ready!), confirm `LEFT`/`RIGHT` rule<br>• **M6/7:** Clone `FreeRTOS-Kernel` & compile 2-task blinky on `pico2_w`<br>• **M1:** Write `comms/protocol.c` + Flask skeleton (`--mock` mode)<br>• **M2:** Print ArUco markers (`DICT_4X4_50`) + A3 grid test sheet<br>• **M4/5:** Lock A3 grid dimensions in `app/config.h` + start `state_machine.h/.c`<br>• **M3:** Open `MS_02_Team_49_Diagram.slx` and map out all MS_03 Stateflow actions | FreeRTOS builds on Pico 2 W; all branches active; contracts frozen |
| **Day 2 — Thu, Nov 26** | **Core Subsystems Built Independently** | • **M6/7:** Implement `rtos_objects` + all 6 FreeRTOS tasks + `app/main.c`<br>• **M4/5:** Finish `state_machine.c` (all 4 phases + edge cases) + calibrate `STEP_FORWARD_MS` & `PIVOT_90_DEG_MS` on the real car<br>• **M1:** Finish Flask UI (keypad, maze grid, arrows, exact messages) + `serial_bridge.py` (`pyserial`)<br>• **M2:** Finish `calibrate.py` (homography) + `vision_tracker.py` (debounced `(row, col)` + lost-marker detection)<br>• **M3:** Complete all Stateflow actions matching C drivers & state machine | Every subsystem passes its standalone test (Pico via serial, Flask via `--mock`, OpenCV on A3, Stateflow simulates) |
| **Day 3 — Fri, Nov 27** | **Full Hardware + Software Integration** | • **M1 + M4/5 + M6/7:** Connect Flask $\leftrightarrow$ Pico (`COM5`) and pilot the real car on the maze under FreeRTOS<br>• **M2 + M1:** Plug `vision_tracker.py` into Flask; verify `SYNCED`, `DESYNC DETECTED` (1 s pause + snap), and `car NOT VISIBLE`<br>• **M4/5:** Tune dual-confirmed win (limit switch + camera) $\rightarrow$ LED Blue + electromagnet OFF + servo $90^\circ$/2 s + step back + Reset<br>• **M3:** Sync any final tweaks into `MS_03_Team_49_Diagram.slx` | Full Phase 1 $\rightarrow$ Phase 4 playthrough works end-to-end |
| **Day 4 — Sat, Nov 28 (Target Finish)** | **Verification, Proof & Video** | • **M6/7:** Measure task WCETs & stack watermarks; finalize RM schedulability table<br>• **M5 + Team:** Neat station wiring/mounting; run 3 consecutive full demos cleanly<br>• **All:** Record narrated **`MS_03_Team_49_Video.mp4`**, finalize **`MS_03_Prompts.txt`**, clean build check, push final `MS_03/` | **Project 100% complete & pushed on Nov 28!** |

---

## 6. Final Submission Checklist (`MS_03/` on GitHub)
- [ ] `MS_03/MS_03_Team_49_Video.mp4` — narrated video of the **complete** working system (sensors, actuators, web UI, ArUco vision, desync, win reward, reset)
- [ ] `MS_03/MS_03_Team_49_Code/` — all C/C++ code, `CMakeLists.txt`, `FreeRTOSConfig*.h`, `laptop_web/`, `laptop_vision/`
- [ ] `MS_03/MS_03_Team_49_Diagram.slx` — completed & validated MATLAB Stateflow model
- [ ] `MS_03/MS_03_Prompts.txt` — concise list of prompts used (NO full chat histories)
- [ ] Repo access verified for `guc.met.csen701@gmail.com`
