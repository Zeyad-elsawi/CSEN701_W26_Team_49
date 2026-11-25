# MS_03 Context — Logic Grid Car (Team 49) — CSEN701 Embedded Systems Architecture

> **Status: BASE SCAFFOLD + FIXED HAL DRIVERS + 3 INTERFACE CONTRACTS READY (no MS_03 RTOS/state-machine/web/CV implementation yet).**
> - All 9 HAL drivers in `MS_03/MS_03_Team_49_Code/drivers/` are copied from MS_02, fixed (PWM divider bug, confirmed Active-HIGH relay & glitch-free init, ~9× faster non-blocking LCD with dirty cache and no HAL `printf`, RTOS-aware delays, non-blocking sensor debouncing), and compile cleanly for `pico2_w`.
> - All 3 shared interface contract stubs (`comms/protocol.h`, `laptop_vision/vision_tracker.py`, `app/sm_types.h`) are created and verified (C build + Python syntax check).
> - Software & modeling work is split across 7 members (with **3 members — M5, M6, M7 — sharing FreeRTOS** and **zero physical work in the software plan**) targeting **Saturday, Nov 28, 2026** (see `MS_03/IMPLEMENTATION_PLAN.md`).
> - Sources: `MS_03/docs/` (MS_03 Description, Project embedded, Tutorial 4, Tutorial 7, Tutorial 8) plus a read-only inspection of `MS_02_Team_49/`.

## 0. Working rules for any agent/engineer using this file
1. **All MS_03 work goes in `MS_03/MS_03_Team_49_Code/`.** Deliverable files live in `MS_03/`.
2. **`MS_01_Team_49/` and `MS_02_Team_49/` are READ-ONLY.** Copy what we reuse into MS_03; never edit the originals (they are already-submitted milestones).
3. The user is a **beginner in hardware/embedded**: explain wiring, power, and RTOS concepts plainly, and warn before anything that can damage hardware (3.3 V GPIO, common ground, motor/solenoid supplies).
4. Follow the Tutorial 4 layering: `Application → HAL (one .h/.c per device) → MCAL (Pico SDK)`. Application code never touches registers, pin numbers or polarity.
5. Do not commit/push unless asked.

## 0.5 Decisions locked by the team (2026-11-25)
| # | Decision | Consequence for the design |
|---|---|---|
| L1 | **Laptop hosts the web UI (Flask) and talks to the Pico over USB-serial** (the Pico is *not* the web server). | Transport = USB CDC stdio (already works, COM5 @115200 8N1, `pico_enable_stdio_usb`). No Wi-Fi/lwIP needed ⇒ keep `pico_cyw43_arch_none`; Wi-Fi demo-room risk disappears. Protocol stays transport-agnostic (`comms/protocol.h`). Needs `pip install pyserial` on the laptop. |
| L2 | **Reward on win = BOTH:** electromagnet → **0** (de-energised, plate drops) **and** servo rotates (90° for 2 s). | Sequence on a verified win: motors stop → RGB **Blue** → solenoid OFF → servo 90° for 2 s then back to 0° → car does **one step back** → web shows the winning message. Solenoid is **ON (holding) during the whole game and at reset**. Relay confirmed **Active-HIGH** (`GP21 = HIGH` holds, `LOW` releases). |
| L3 | **Arrow commands are relative to the car (its heading), not to the map.** | The firmware/state machine (`app/sm_types.h`) and web UI track **position (row, col) + heading** (N/E/S/W). The ArUco marker also gives heading. Exact `LEFT`/`RIGHT` rule (pivot in place vs. pivot + forward) to be confirmed before writing `state_machine.c`. |
| L4 | **Reset = software state reset** (car is returned to `START` manually outside firmware). | Firmware does **not** drive back. Reset button / Web Reset = software reset only: stop motors, solenoid ON (re-arm), servo 0°, clear virtual state (pos = START, heading = START heading), UI back to keypad. |
| L5 | **Maze geometry is parameterized in `app/config.h`** (default A3 `4 × 2` grid, `100 mm` cells). | `MAZE_ROWS=2`, `MAZE_COLS=4`, `MAZE_CELL_MM=100`, `START`/`END`, `STEP_FORWARD_MS`, and `PIVOT_90_DEG_MS` live in `app/config.h` so changing dimensions or step timings later is a single-header edit. |
| L6 | **Pure-software 7-member sprint finishing Saturday, Nov 28, 2026 (3 members on RTOS).** | **M1** Web+Protocol, **M2** AI Vision, **M3** MATLAB Stateflow, **M4** Pure-C State Machine (`state_machine.*` + `config.h`), **M5** RTOS I/O Tasks (`sensor`/`feedback`/`display`), **M6** RTOS Kernel + `rtos_objects` + RM Proof, **M7** RTOS Control/Comms Tasks (`motor`/`comm`/`supervisor`) + `main.c`/`CMakeLists.txt` (see `IMPLEMENTATION_PLAN.md`). |

## 1. Deadlines & deliverables (MS_03 Description, p.4–5)
- **Team target finish:** **Saturday 28 November 2026** *(official course submission deadline: Thursday 15 December 2026, 11:59 PM)*.
- Submission via `Zeyad-elsawi/CSEN701_W26_Team_49`, folder `MS_03/`; course email `guc.met.csen701@gmail.com` must be invited.
- Evaluation (live demo) time/place: **announced later**.
- Deliverables inside `MS_03/`:
  1. `MS_03_Team_49_Video.mp4` — narrated video of the **complete** working system (sensors, actuators, web UI, ArUco vision, desync, win reward, reset).
  2. `MS_03_Team_49_Code/` — C/C++ code, `CMakeLists.txt`, FreeRTOS configs, `laptop_web/`, `laptop_vision/`.
  3. `MS_03_Team_49_Diagram.slx` — completed & validated MATLAB Stateflow chart.
  4. `MS_03_Prompts.txt` — concise prompts log (**not** whole chat histories).

## 2. What MS_03 Software & Modeling Requires (MS_03 Description)
1. **Embedded control logic (M4):** full project logic, proper timing across all sensors/actuators, **error handling for edge cases and invalid inputs**, layered HAL drivers, clean/documented code.
2. **AI twist integrated (M2):** model **runs on the laptop**, reliable outputs **influencing the state machine**, handles edge cases (unclear inputs / missed detections / out-of-bounds).
3. **Web interface (M1):** browser UI (runs on laptop Flask per L1), responsive/real-time updates, reliable communication with Pico (`AI Model / Web Server ↔ Pico SDK`).
4. **Stateflow chart completed (M3):** all previously-empty functions filled with real logic matching MS_02/MS_03 drivers; logic scheduled using RTOS.
5. **RTOS scheduling — FreeRTOS on Pico SDK (M5, M6 & M7):**
   - Separate tasks (sensor acquisition, actuator control, display/feedback, laptop communication, state-machine/supervisor).
   - Independent time-critical activities → **parallel tasks**; ordered stages → **consecutive via state machine + task synchronization**, not blocking loops.
   - **Justified priorities, periods, and stack sizes** (Rate Monotonic analysis); `vTaskDelay`/`vTaskDelayUntil` or blocking waits — **no busy-wait loops**.
   - **Queues / semaphores / event groups / mutexes** for inter-task communication and protecting shared resources (LCD/I2C, USB stdio); **no unprotected shared globals**.
   - **Short ISRs** deferring work via `...FromISR` APIs if interrupts are used.

## 3. Project 3: Logic Grid Car — Required Behavior & Exact UI Strings
| Item | Spec |
|---|---|
| Inputs | Web keypad (4-digit code), capacitive orb, web directional commands, limit switch (maze end), overhead USB webcam (ArUco on car roof) |
| Outputs | 2 DC geared motors (L298N), electromagnet/solenoid (relay), servo motor (90°/2 s), RGB LED, passive piezo buzzer, 16x2 I2C LCD, Flask web UI |
| AI twist | Computer-vision position verification (ArUco → maze cell vs. virtual cell); slips/wrong turns/collisions detected as desync and handled automatically |

- **Phase 1 (Keypad):** Initially only 4-digit keypad + `START` (maze & arrows hidden). Correct code (`4915`) unlocks maze, virtual car icon, and 4 arrows → Phase 2. Wrong code → **`"CODE INVALID: ACCESS DENIED."`**
- **Phase 2 (Mobility & Bio-Auth):** Orb active → **RGB Green**, ready. Orb inactive → **RGB Red + buzzer 3 s**. Arrow press while active → move 1 step (ignore presses until complete). Arrow press while inactive → ignore & display **`"AUTHENTICATION FAILED: PLACE HAND ON ORB TO ACTIVATE."`**
- **Phase 3 (Vision Verification):** After every step, camera reads ArUco → cell. Match → **`"SYNCED"`**. Mismatch → **`"DESYNC DETECTED"`**, pause controls, snap virtual icon to camera cell, re-enable after **1 s**. Marker occluded → **`"car NOT VISIBLE"`**, pause controls until marker detected again.
- **Phase 4 (Reward & Riddle — Decision L2):** Limit switch triggered **AND** camera confirms `END` cell (both required) → stop motors → **RGB Blue** → electromagnet OFF (drops reward plate) → servo `90°` for **2 s** then `0°` → car executes **1 step back** → web shows **`"You have successfully completed the maze!"`**
- **Reset (Decision L4):** Reset button / Web Reset stops motors, re-energizes electromagnet, sets servo `0°`, clears virtual state `(row, col, heading)`, returns web UI to Phase 1 keypad.

## 4. Course Rules from Tutorials 4, 7 & 8
- **Tutorial 7 (FreeRTOS & Scheduling):** Single core (`configNUMBER_OF_CORES=1`); **larger FreeRTOS priority number = higher priority**; check `xTaskCreate() == pdPASS` and queue/mutex `!= NULL`; stack in 4-byte words (`~256–512` small, `1024` for `printf`); Rate Monotonic (`shorter period ⇒ higher priority`, check utilization bound & response-time analysis); `vTaskDelayUntil` for periodic tasks; **data → queue** (`xQueueOverwrite` len-1 = mailbox), **shared device → mutex** (priority inheritance built in); short critical sections, fixed lock order, `...FromISR` in ISRs; set `configCHECK_FOR_STACK_OVERFLOW=2` + `vApplicationStackOverflowHook()` while developing and verify via `uxTaskGetStackHighWaterMark()`.
- **Tutorial 8 (Comms):** 3 links in our system — **USB-Serial** (Laptop ↔ Pico, COM5 @ 115200 8N1, newline ASCII), **I2C** (`i2c0` GP0/GP1 @ 100 kHz, addr `0x27` for LCD with 2 ms timeouts), **HTTP/SSE** (Browser ↔ Laptop Flask). Hardware UART on GP0/GP1 is unused (pins taken by LCD); SPI unused.
- **Tutorial 4 (Drivers):** Layered `Application → HAL (.h/.c) → MCAL (Pico SDK)`; include guards + `#ifndef` pin macros; polarity private inside `.c`; valid PWM `DIV ∈ [1.0, 255.9375]`; true 100% duty at `TOP=255` needs `CC=256`; 1 ms dead-time before H-bridge reversal; 3.3 V GPIO only.

## 5. Hardware & Pin Map Reference (Verified from MS_02)
Board: **Raspberry Pi Pico 2 W** (`PICO_BOARD=pico2_w`, RP2350, `clk_sys ≈ 150 MHz`).

| Device | GPIO | Notes |
|---|---|---|
| I2C LCD 16x2 (HW-61/PCF8574T, addr `0x27`/`0x3F`), `i2c0` | SDA **GP0**, SCL **GP1** | 100 kHz, 2 ms timeouts, ~22 ms/changed row (0 ms cached); VCC from VBUS 5 V |
| L298N Left Motor | fwd **GP4**, rev **GP3**, ENA **GP10** | 2.5 kHz PWM on GP4/GP3 (`DIV=234.4`), 20 kHz on GP10 |
| L298N Right Motor | fwd **GP2**, rev **GP5**, ENB **GP11** | 2.5 kHz PWM on GP2/GP5 (`DIV=234.4`), 20 kHz on GP11 |
| Passive Piezo Buzzer (~2 kHz PWM) | **GP6** | Slice 3A |
| RGB LED (Common-Cathode, `RGB_ACTIVE_HIGH=1`) | R **GP7**, G **GP8**, B **GP9** | Glitch-free init |
| Capacitive Touch Orb (Active-HIGH, pull-down) | **GP15** | Power from `3V3(OUT)`; debounced (`cap_touch_sample`) |
| Roller Lever Limit Switch (Active-LOW, pull-up) | **GP16** | `COM → GND`; debounced (`limit_switch_sample`) |
| Servo SG90 (50 Hz, 500–2400 µs) | **GP17** | Slice 0B, 5 V from VBUS |
| Relay → JF-0530B Solenoid (12 V, ~1 A) | **GP21** | **Confirmed Active-HIGH** (`ELECTROMAGNET_RELAY_ACTIVE_LOW=0`: HIGH holds, LOW releases) |
| Reset Pushbutton (Active-LOW, pull-up) | **GP28** | Debounced (`button_sample`) |

**Free header GPIOs:** GP12, GP13, GP14, GP18, GP19, GP20, GP22, GP26, GP27. (**Do NOT use GP23/24/25/29** — internal CYW43.)

## 6. MS_02 Audit & Current Status of MS_03 Base
| Component | MS_02 Issue Found | MS_03 Status |
|---|---|---|
| `cap_touch_sensor`, `limit_switch`, `button_driver` | Raw GPIO reads only, no debounce/edges | ✅ **FIXED in `drivers/`** — added non-blocking `*_sample()` debounce (40 ms) + edge events + `*_get_stable()` |
| `rgb_led_driver` | Clean; lacked state getter & glitch-free init | ✅ **FIXED in `drivers/`** — added glitch-free init, `#ifndef RGB_ACTIVE_HIGH`, `rgb_led_get_color()` |
| `buzzer_driver`, `servo_driver` | `buzzer_beep_ms` / `servo_release_reward` used blocking `sleep_ms` | ✅ **FIXED in `drivers/`** — clamped PWM DIVs, added `buzzer_set_tone`/`buzzer_is_active`/`servo_get_angle`, made blocking helpers RTOS-aware (`vTaskDelay` under FreeRTOS) |
| `lcd_driver` | ~65–80 ms/row busy-wait, `printf` in HAL, blind 192 ms stalls if unplugged | ✅ **FIXED in `drivers/`** — ~22 ms/changed row (0 ms cached), removed HAL `printf`, returns `bool` on `lcd_init()` and skips writes if NACKed, added `lcd_update_line()` dirty cache + RTOS delays |
| `motor_driver` | 1 kHz on GP2–GP5 overflowed `DIV=586 > 255.94`; 100% duty notch; blocking `sleep_ms(1)` | ✅ **FIXED in `drivers/`** — changed to 2.5 kHz (`DIV=234.4`) + DIV clamp, `CC=256` at max speed, RTOS-aware 1 ms dead-time, added signed `car_drive(L, R)` |
| `electromagnet_driver` | Polarity comment/code mismatch; boot glitch risk | ✅ **FIXED in `drivers/`** — confirmed **Active-HIGH** (`ELECTROMAGNET_RELAY_ACTIVE_LOW=0`), aligned docs & code, glitch-free `electromagnet_init_state()` |
| Shared Contracts (A/B/C) | Did not exist | ✅ **STUBBED & VERIFIED** — `comms/protocol.h`, `laptop_vision/vision_tracker.py`, `app/sm_types.h` |
| State Machine (`app/`) | MS_02 dummy 8-stage loop | ⏳ **TO BUILD (M4)** — MS_02 `main.c` preserved in `hw_selftest/`; build pure-C `app/state_machine.c/.h` + `app/config.h` |
| FreeRTOS Kernel & 6 Tasks | Not installed / not built | ⏳ **TO BUILD (M5, M6 & M7)** — **M6:** `FreeRTOS-Kernel` + `rtos_objects.*` + RM proof; **M5:** `sensor`/`feedback`/`display` tasks; **M7:** `motor`/`comm`/`supervisor` tasks + `app/main.c` + `CMakeLists.txt` |
| Web UI + Comms | Not built | ⏳ **TO BUILD (M1)** — `comms/protocol.c`, `laptop_web/serial_bridge.py` (`pyserial` + `--mock`), Flask UI |
| AI Vision (ArUco) | Not built | ⏳ **TO BUILD (M2)** — `laptop_vision/calibrate.py` + finish `laptop_vision/vision_tracker.py` |
| MATLAB Stateflow | MS_02 `.slx` had empty actions | ⏳ **TO BUILD (M3)** — complete & validate `MS_03/MS_03_Team_49_Diagram.slx` |

## 7. Environment Facts (Checked on This PC)
- Windows; Pico SDK at `C:/VSARM/sdk/pico/pico-sdk` (`PICO_SDK_PATH`); ARM GNU toolchain 14.2; CMake + Ninja; flash via BOOTSEL `.uf2` drag-and-drop.
- `MS_03/build.ps1` compiles cleanly right now (`ms_03_team_49.uf2`, zero errors without FreeRTOS yet).
- **FreeRTOS-Kernel is NOT yet cloned** (only `C:\VSARM\sdk\pico\pico-examples\freertos` exists; config templates already copied into `MS_03_Team_49_Code/`). Clone `FreeRTOS-Kernel` (with RP2350 ARM Cortex-M33 port) to `C:/VSARM/sdk/pico/FreeRTOS-Kernel` and set `$env:FREERTOS_KERNEL_PATH` (auto-detected if placed alongside `pico-sdk`).
- Python 3.12.5 has **OpenCV 4.11 (`cv2`) and Flask** installed; **`pyserial` needs `pip install pyserial`**. MATLAB is not installed on this PC (Member 3 runs MATLAB / MATLAB Online).

## 8. Remaining Software Design Confirmation
- **`LEFT`/`RIGHT` exact step behavior:** Confirm car-relative default = **pivot 90° in place** (`UP`=fwd 1 cell, `DOWN`=back 1 cell) vs. *pivot 90° + fwd 1 cell* before Member 4 codes `state_machine.c` and Member 3 finalizes `MS_03_Team_49_Diagram.slx`.

## 9. Planned FreeRTOS Architecture (Members 5, 6 & 7 — see `IMPLEMENTATION_PLAN.md` §4)
Single-core FreeRTOS (`configNUMBER_OF_CORES=1`, tick `1000 Hz`, larger priority = higher priority, Rate Monotonic):

| Task | Owner | Role | Period / trigger | Est. WCET | Prio | Stack (words) |
|---|---|---|---|---|---|---|
| `motor_task` | **M7** | executes step/pivot; polls `BIT_MOTION_ABORT` | event (`xMotorQueue`), 10 ms ticks while moving | ~1 ms/tick | 6 | 512 |
| `sensor_task` | **M5** | calls `*_sample()` (debounced orb, limit, reset); posts edges | 20 ms (`vTaskDelayUntil`) | ~1 ms | 5 | 384 |
| `comm_task` | **M7** | USB-serial RX parser (`protocol.c`) & TX drain (`xUsbTxMutex`) | 20 ms (`vTaskDelayUntil`) | ~2 ms | 4 | 1024 |
| `supervisor_task` | **M7** | runs `sm_handle_event()`; dispatches output queues | blocks on `xEventQueue` (50 ms timeout) | ~2 ms | 3 | 768 |
| `feedback_task` | **M5** | sole owner of RGB, buzzer, electromagnet relay, servo | blocks on `xFeedbackQueue` | ~1 ms | 2 | 384 |
| `display_task` | **M5** | sole owner of I2C LCD (`xI2cMutex`), `lcd_update_line()` | 500 ms (`vTaskDelayUntil`) | ~22 ms when changed, 0 ms idle *(100 kHz I2C)* | 1 | 512 |

RM sanity check (estimates — Member 6 verifies with runtime measurements):
$U \approx \frac{1}{20} + \frac{2}{20} + \frac{2}{50} + \frac{1}{100} + \frac{22}{500} = 0.244 \le 0.743$ ($n=5$ bound) $\Rightarrow$ comfortably schedulable.

**Shared RTOS Objects (Member 6 — `tasks/rtos_objects.h/.c`):** `xEventQueue`, `xMotorQueue`, `xFeedbackQueue`, `xTxQueue`, `xDisplayMailbox` (len-1 `xQueueOverwrite`), `xSysEvents` event group (`BIT_MOTION_ABORT`, `BIT_ORB_ACTIVE`), `xI2cMutex`, `xUsbTxMutex`, and FreeRTOS software timers (3 s buzzer, 1 s desync, 2 s servo).

## 10. Current Folder Layout in `MS_03/`
```text
MS_03/
├── .gitignore                      # Ignores build/, .venv/, __pycache__/, *.pyc
├── build.ps1                       # One-command build helper for MS_03 (verified working)
├── monitor.ps1                     # Serial monitor helper (COM5 @ 115200)
├── context.md                      # This file
├── IMPLEMENTATION_PLAN.md          # 7-member software split (M5/6/7 on RTOS) & 4-day sprint (Nov 25–28)
├── MS_03_Prompts.txt               # Prompts log starter (deliverable #4)
├── docs/                           # Course PDFs (read-only reference)
└── MS_03_Team_49_Code/             # Single submission code folder
    ├── CMakeLists.txt              # Pico 2 W + drivers + FreeRTOS-Kernel hook (M7 updates source list)
    ├── FreeRTOSConfig.h            # Copied from pico-examples/freertos (M6 finalizes)
    ├── FreeRTOSConfig_examples_common.h
    ├── FreeRTOS_Kernel_import.cmake
    ├── app/
    │   ├── config.h                # Grid, timing & priority constants (M4 owns)
    │   ├── sm_types.h              # Contract C — shared pure-C events/commands/mailboxes (DONE)
    │   └── main.c                  # Base stub -> FreeRTOS startup (M7 wires)
    ├── drivers/                    # All 9 HAL driver .h/.c pairs (FIXED & verified)
    ├── comms/
    │   └── protocol.h              # Contract A — USB-serial ASCII parser/formatter header (DONE; M1 adds protocol.c)
    ├── tasks/                      # Empty (.gitkeep) — M5 (I/O tasks), M6 (rtos_objects), M7 (motor/comm/supervisor)
    ├── laptop_web/                 # Empty (.gitkeep, templates/, static/) — M1 Flask UI + serial_bridge.py
    ├── laptop_vision/
    │   └── vision_tracker.py       # Contract B — Python VisionTracker stub (DONE; M2 fills OpenCV/ArUco)
    └── hw_selftest/
        └── ms02_hw_selftest_main.c.txt  # Preserved MS_02 main.c reference
```

## 11. References Inside the Repo
- Requirements & theory: `MS_03/docs/MS_03 Description.pdf`, `Project embedded.pdf`, `Tutorial 4 (4).pdf`, `Tutorial 7 (3).pdf`, `Tutorial 8 (4).pdf`.
- Team plan: `MS_03/IMPLEMENTATION_PLAN.md`.
- MS_02 (read-only): `MS_02_Team_49/MS_02_Team_49_Code/`, `MS_02_Team_49/claude.md`, `MS_02_Team_49_Diagram.slx`.
