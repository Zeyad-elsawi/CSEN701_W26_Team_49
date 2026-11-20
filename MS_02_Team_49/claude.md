# CSEN701 Embedded Systems Architecture — Project Context & Architecture (`MS_02_Team_49`)

## 1. Project Identity & Metadata
- **Course:** CSEN701 — Embedded Systems Architecture (German University in Cairo - GUC)
- **Team:** Team 49
- **Milestone:** Milestone 2 (`MS_02`) — Hardware Core, HAL Drivers & Stateflow Modeling
- **Deadline:** Monday, November 23rd, 2026 at 11:59 PM
- **Target Microcontroller:** Raspberry Pi Pico 2 W (`PICO_BOARD = pico2_w` / RP2350 architecture, using Pico C/C++ SDK)
- **Assigned Project:** Vehicles Theme — **Project 3: Logic Grid Car**
- **Active Workspace Directory:** `c:/Users/Zeyad Elsawi/Desktop/Embedded/MS_02_Team_49`

### User Profile & Communication Preferences (CRITICAL)
- **Experience Level:** The user is a beginner in hardware and embedded systems and has **not started wiring yet**.
- **Communication Rule:** Always explain hardware concepts, wiring (pin numbers vs. GPIO numbers, breadboard connections, power/ground, resistors, jumpers), and embedded C concepts in clear, beginner-friendly, step-by-step language without assuming prior electronics knowledge. Always highlight safety warnings (e.g., 3.3V vs 5V, common ground) before they wire anything.
- **Confirmed Hardware Choice for MS_02 Verification:** The user has bought an **I2C 1602 LCD Module (`HW-61` backpack with `PCF8574T` chip, I2C address `0x27`, 4 pins: `GND, VCC, SDA, SCL`)**, plus **BOTH** the **5V/12V Electromagnet + Relay Module** AND the **Micro Servo Motor**, along with the full component kit listed in Section 3. We will use **Option B (I2C LCD Display)** AND **Option A (LEDs)** simultaneously to verify sensors, and include drivers for both the Electromagnet (via Relay) and Servo Motor!

### User Profile & Communication Preferences (CRITICAL)
- **Experience Level:** The user is a beginner in hardware and embedded systems and has **not started wiring yet**.
- **Communication Rule:** Always explain hardware concepts, wiring (pin numbers vs. GPIO numbers, breadboard connections, power/ground, resistors, jumpers), and embedded C concepts in clear, beginner-friendly, step-by-step language without assuming prior electronics knowledge. Always highlight safety warnings (e.g., 3.3V vs 5V, common ground) before they wire anything.
- **Confirmed Hardware Choice for MS_02 Verification:** The user has bought an **I2C 1602 LCD Module (`HW-61` backpack with `PCF8574T` chip, I2C address `0x27`, 4 pins: `GND, VCC, SDA, SCL`)**, plus **BOTH** the **5V/12V Electromagnet + Relay Module** AND the **Micro Servo Motor**, along with the full component kit listed in Section 3. We will use **Option B (I2C LCD Display)** AND **Option A (LEDs)** simultaneously to verify sensors, and include drivers for both the Electromagnet (via Relay) and Servo Motor!

---

## 2. Full System Overview: Project 3 — Logic Grid Car
An interactive cyber-physical maze game where an "Agent" pilots a mobile robot car step-by-step through a physical grid maze via a web interface hosted on the Raspberry Pi Pico W / 2 W.

### Core Subsystems
1. **Code Validation & UI Initialization:**
   - Web interface initially hides the maze and directional controls, showing only a **4-digit virtual keypad** and a **START** button.
   - Entering the correct 4-digit clue (e.g., `4915`) unlocks the visual maze grid, virtual car icon, and 4 directional arrow buttons (`UP`, `DOWN`, `LEFT`, `RIGHT`).
   - Entering an invalid code displays: `"CODE INVALID: ACCESS DENIED."`

2. **Bio-Authentication Gating:**
   - A **Capacitive Orb Sensor** (touch sensor) continuously monitors whether the Agent's hand is placed on the orb.
   - **Active (Hand Placed):** RGB LED turns **Green**; movement commands are enabled.
   - **Inactive (Hand Removed):** RGB LED turns **Red** and the **Buzzer** sounds for **3 seconds** as an authentication loss warning.
   - Any directional press while inactive is ignored and displays: `"AUTHENTICATION FAILED: PLACE HAND ON ORB TO ACTIVATE."`

3. **Command Execution & Synchronization:**
   - Pressing a directional arrow (`UP`/`DOWN`/`LEFT`/`RIGHT`) while bio-authenticated triggers **one discrete synchronized step** for both the physical car (via H-bridge & 2 DC geared motors) and the virtual car icon on the web grid.
   - Further button presses are ignored/locked out until the current step completes.

4. **Vision Position Verification (AI Twist — Milestone 3 / Final Phase):**
   - **Important Beginner Note on the Overhead Camera:**
     - Your **Overhead Camera / USB Webcam** is **NOT wired to the Raspberry Pi Pico's GPIO pins**!
     - Why? Because the RP2040 / RP2350 microcontroller does not have the RAM or USB Host driver to run OpenCV ArUco marker detection directly.
     - Instead, the **Overhead USB Webcam plugs into your Laptop/PC** (hanging above the physical maze), where a Python script (`OpenCV` + `cv2.aruco`) detects the ArUco paper marker glued to the top of your car, calculates which maze grid cell $(row, col)$ the car is in, and sends the verification status (`SYNCED`, `DESYNC`, or `NOT_VISIBLE`) to the Pico W over Wi-Fi / HTTP!
     - **For Milestone 2 (`MS_02`):** You do **NOT** need to write a C driver `.c`/`.h` for the USB webcam on the Pico! You only represent the Vision Verification subsystem inside your **MATLAB Stateflow Diagram (`MS_02_Team_49_Diagram.slx`)** (which we included in Section 8).
   - **Match (`Camera Cell == Virtual Cell`):** Web UI displays `"SYNCED"` and normal operation continues.
   - **Mismatch (`Camera Cell != Virtual Cell`, e.g., wheel slip, wrong turn, wall collision):** Web UI displays `"DESYNC DETECTED"`, movement controls pause, the virtual car icon snaps to the camera-measured cell, and controls re-enable after **1 second**.
   - **Marker Occluded/Lost:** Web UI displays `"car NOT VISIBLE"` and movement commands are paused until the ArUco marker is detected again.

5. **Endgame Verification, Reward Release & Reset:**
   - **Dual Endgame Condition:** The car reaches the `END` cell, triggering the physical **Limit Switch (Winning Switch)** AND confirmed by the **Overhead Camera**.
   - **Reward Action:**
     - All motors stop immediately.
     - RGB LED turns **Blue**.
     - *Note on Reward Mechanism (Dual Specification in Project Doc):*
       - **Electromagnet Spec (Subsystems & Phase 4):** Deactivates the **Electromagnet** to drop a metallic reward plate (e.g., printed with `4567`), and the car executes one final step backward to reveal the dropped plate.
       - **Servo Spec ("Reward Logic" bullet, Page 3):** Rotates the **Servo Motor** of the reward box for `90°` for **2 seconds** to release the reward.
       - *(Both drivers should be prepared or clarified with the TA depending on the physical hardware bought).*
     - Web UI displays: `"You have successfully completed the maze!"`.
   - **Reset Logic:** A Reset button returns the car to the `START` cell, re-energizes the electromagnet / resets the reward mechanism, clears the virtual maze state, and returns the web UI to the Phase 1 keypad screen.

---

## 3. Confirmed Hardware Inventory & Peripheral Mapping

The user has purchased the complete hardware kit below:
- **Microcontroller & Power:** Raspberry Pi Pico W / 2 W, 18650 Battery Holder (for motors/electromagnet), 5V Power Bank (for Pico USB power), Solderless Breadboard, Assorted Jumper Wires, Resistors.
- **Chassis & Mobility:** 2WD Mobile Robot Car Chassis Kit with Castor Wheel, 2x DC TT Gear Motors, L298N (or L293D) Dual H-Bridge Motor Driver.
- **Sensors:** Capacitive Touch Sensor Module (Orb), Roller Lever Limit Switch (Maze End), Push Buttons (Reset / Test), Overhead Camera Module / Standard USB Webcam (for Phase 3 ArUco vision).
- **Actuators & Displays:** I2C 1602 LCD Module (`HW-61` / `PCF8574T`, 4-pin `GND, VCC, SDA, SCL`), RGB LED Module, 5V Buzzer, 5V/12V Electromagnet + Relay Module, Micro Servo Motor (SG90).

| Component | Role / Subsystem | Signal Type | Pico SDK / MCAL Interface | Notes & Electrical Constraints |
| :--- | :--- | :--- | :--- | :--- |
| **Capacitive Touch Sensor Module** (TTP223) | Bio-Authentication Gating (Orb) | Digital Input | `gpio_init`, `gpio_set_dir(..., GPIO_IN)` | Power `VCC` from `3V3(OUT)`. Outputs `HIGH` (`3.3V`) when touched. |
| **Roller Lever Limit Switch** | Endgame Detection (Maze End) | Digital Input | `gpio_init`, `gpio_set_dir(..., GPIO_IN)`, `gpio_pull_up` | Wire `COM` to `GND` and `NO` (Normally Open) to GPIO with internal pull-up (`ACTIVE_LEVEL = 0`). |
| **Push Buttons** | System Reset / Testing | Digital Input | `gpio_init`, `gpio_set_dir(..., GPIO_IN)`, `gpio_pull_up` | Wire one leg to `GND` and the other leg to GPIO with internal pull-up (`ACTIVE_LEVEL = 0`). |
| **I2C 1602 LCD Module** (`HW-61` / `PCF8574T`) | **MS_02 Sensor Verification (Option B)** | I2C Bus (`SDA`, `SCL`) | `hardware_i2c` (`i2c0` at `100 kHz`, Address `0x27`) | Only **4 wires** (`GND`, `VCC`, `SDA`, `SCL`). Adjust the blue potentiometer screw on the back if characters look faint/blocks. |
| **2x DC TT Gear Motors + L298N H-Bridge** | Car Mobility (Left & Right Drive) | 2x PWM Outputs (`ENA`, `ENB`) + 4x Digital Outputs (`IN1`–`IN4`) | `hardware_pwm` (`~20 kHz`) + `pico_stdlib` (`gpio_put`) | **Remove ENA/ENB jumpers.** Common GND between battery holder and Pico. **Never connect L298N +5V to Pico!** |
| **RGB LED Module** | Bio-Auth & Endgame Status (Red, Green, Blue) | 3x Digital Outputs (or PWM) | `pico_stdlib` (`gpio_put`) or `hardware_pwm` | Connects `R`, `G`, `B` to 3 GPIOs and `-`/`GND` to Ground (if Common Cathode module). |
| **5V Buzzer** | 3-Second Auth-Loss Warning | Digital Output (or PWM) | `pico_stdlib` (`gpio_put`) or `hardware_pwm` | Triggered for 3s when hand leaves Capacitive Orb. |
| **Electromagnet + Relay Module** | Reward Plate Release | 1x Digital Output (drives Relay `IN`) | `pico_stdlib` (`gpio_put`) | Pico GPIO drives Relay `IN` pin; Relay `COM`/`NO` switches battery power to the Electromagnet safely. |
| **Micro Servo Motor** (SG90) | Reward Box Release (`90°` for 2s) | 50 Hz PWM Output (`1 ms`–`2 ms` pulse) | `hardware_pwm` | Power `VCC` (Red) from `VBUS` (`5V`), `GND` (Brown) to `GND`, Signal (Orange) to GPIO (`3.3V` PWM). |

> **CRITICAL RP2040 / RP2350 ELECTRICAL RULE (From Tutorial 4):**
> GPIO pins operate at **3.3 V logic** and are **NOT 5 V tolerant**. Always power digital sensors from the Pico's `3V3(OUT)` pin (Pin 36) so their signal pins never exceed 3.3 V.

---

## 4. Milestone 2 (`MS_02`) Specific Deliverables & Requirements

Milestone 2 focuses on building the physical hardware core, writing modular **HAL Drivers (`.h` and `.c` pairs)** for every sensor and actuator, verifying them via test firmware, and designing a **MATLAB Stateflow Model** of the full system.

### 4.1 Hardware & Embedded C Driver Tasks
1. **Modular Driver Architecture:**
   - Every sensor and actuator in the project must have its own `.h` and `.c` driver file pair inside the code directory.
2. **Sensor Verification (Must implement at least one of the two methods):**
   - **Method A (Actuator/LED Synchronization):**
     - *Digital Sensors* (Capacitive Touch Orb, Limit Switch, Pushbuttons): Synchronize with corresponding LEDs that turn `ON` when the sensor is active and `OFF` when inactive.
     - *Analog Sensors* (if any): Vary LED brightness via PWM proportionally to the analog sensor reading.
   - **Method B (LCD Display):**
     - Interface an LCD display with the microcontroller and display live sensory readings/states as LCD messages.
3. **Actuator Verification:**
   - Write functional dummy-control Embedded C code that exercises and varies the performance of **every actuator** through its driver (e.g., varying DC motor speeds & directions forward/reverse/stop, cycling RGB LED colors, toggling the Buzzer, toggling the Electromagnet, sweeping the Servo motor) to prove driver correctness.

### 4.2 Modeling Task (MATLAB Stateflow)
Create a Stateflow diagram (`MS_02_Team_49_Diagram.slx`) modeling the entire system and explicitly demonstrating:
1. **Concurrency** (Parallel `AND` states running simultaneously, e.g., Bio-Authentication Monitoring, Mobility/Step Execution, Vision Verification, and UI/Display Manager).
2. **Orthogonality** (Independent parallel subsystems that do not combinatorially explode state space).
3. **Broadcasting** (Events/signals emitted from one orthogonal region triggering transitions in another, e.g., `AUTH_LOST`, `STEP_DONE`, `DESYNC_EVENT`, `END_REACHED`, `RESET_PRESSED`).
4. **Hierarchy** (Superstates grouping substates cleanly, e.g., `Active_Gameplay` containing `Idle_Waiting`, `Moving_Step`, `Verifying_Vision`, `Desync_Recovery`, and `Endgame_Reward` containing `Drop_Plate`, `Reverse_Step`, `Rotate_Servo`).

### 4.3 Submission Guidelines & Naming Conventions
All deliverables must be placed inside a folder named `MS_02` in the GitHub repository:
1. `MS_02_Team_49_Video.mp4` — 2-minute narrated video demonstrating all working sensors and actuators on the project body.
2. `MS_02_Team_49_Code/` — Single folder containing all `.c`/`.h` source files and `CMakeLists.txt`.
3. `MS_02_Team_49_Diagram.slx` — MATLAB Simulink/Stateflow model file.
4. `MS_02_Prompts.txt` — Text file listing prompts used during coding/debugging (NOT entire chat histories).

---

## 5. Software Architecture & Coding Standards (Tutorial 4 Rules)

### 5.1 Three-Layer Architecture
```
+-------------------------------------------------------+
|                   Application Layer                   |
|                        main.c                         |
|  (System behavior, test loops, state machine logic;   |
|   NEVER touches registers, pin numbers, or polarity)  |
+-------------------------------------------------------+
                           |
                           v
+-------------------------------------------------------+
|         HAL (Hardware Abstraction Layer)              |
|   motor_driver, rgb_led_driver, buzzer_driver,        |
|   cap_touch_sensor, limit_switch, electromagnet,      |
|   servo_driver, lcd_driver  (.h and .c pairs)         |
+-------------------------------------------------------+
                           |
                           v
+-------------------------------------------------------+
|        MCAL (Microcontroller Abstraction Layer)       |
|   Pico SDK: pico/stdlib.h, hardware/pwm.h,            |
|             hardware/adc.h, hardware/i2c.h            |
+-------------------------------------------------------+
                           |
                           v
+-------------------------------------------------------+
|              RP2040 / RP2350 Registers                |
+-------------------------------------------------------+
```

### 5.2 Strict Driver Design Rules (From Tutorial 4)
1. **Header (`.h`) — The Interface:**
   - Always wrap in `#ifndef <MODULE>_H` / `#define <MODULE>_H` / `#endif` include guards.
   - Define default board wiring pin macros wrapped in `#ifndef` so builds can override them if needed:
     ```c
     #ifndef LIMIT_SWITCH_PIN
     #define LIMIT_SWITCH_PIN 18
     #endif
     ```
   - Expose semantic function prototypes speaking in **domain meaning** (`is_triggered`, `motor_control(speed, forward)`, `rgb_set_color(...)`), NEVER raw voltages or duty cycles.
2. **Implementation (`.c`) — The Internals:**
   - Include its own `.h` first so the compiler verifies prototype consistency.
   - Keep sensor polarity (`ACTIVE_LEVEL = 0` or `1`) and internal driver state (`static bool dir_forward;`) strictly private inside the `.c` file.
   - Mark internal helper functions `static`.
3. **RP2040 / Pico 2 W Technical Reference (Tutorial 4):**
   - **GPIO:** `gpio_init(pin)`, `gpio_set_dir(pin, GPIO_OUT/GPIO_IN)`, `gpio_put(pin, val)`, `gpio_get(pin)`, `gpio_xor_mask(1u << pin)`, `gpio_pull_up(pin)`, `gpio_pull_down(pin)`.
   - **ADC:** 12-bit SAR ADC (`0`–`4095`), $V_{\text{ref}} = 3.3\text{ V}$, $\text{LSB} \approx 0.81\text{ mV}$. Pins: `GP26` (`ADC0`), `GP27` (`ADC1`), `GP28` (`ADC2`). Requires `#include "hardware/adc.h"` and `hardware_adc` in `CMakeLists.txt`.
   - **PWM:** 8 slices (`0`–`7`), 2 channels per slice (`A` and `B`).
     - $\text{Slice} = \lfloor \text{GPIO} / 2 \rfloor \pmod 8$, Channel = `A` (even GPIO) or `B` (odd GPIO).
     - Channels `A` and `B` on the **same slice share the same frequency (`TOP` and `DIV`)** but have independent duty cycles (`CC`).
     - Formula:
       $$f_{\text{PWM}} = \frac{f_{\text{sys}}}{\text{DIV} \times (\text{TOP} + 1)}, \quad D = \frac{\text{CC}}{\text{TOP} + 1}$$
     - Note: With $\text{TOP} = 255$, $100\%$ duty cycle requires $\text{CC} = 256$ ($\text{TOP} + 1$).
     - Setup sequence: `gpio_set_function(pin, GPIO_FUNC_PWM)` $\rightarrow$ `pwm_gpio_to_slice_num(pin)` $\rightarrow$ `pwm_set_wrap(slice, top)` $\rightarrow$ `pwm_set_clkdiv(slice, div)` $\rightarrow$ `pwm_set_gpio_level(pin, cc)` $\rightarrow$ `pwm_set_enabled(slice, true)`.
   - **L298N H-Bridge Motor Safety:**
     - Target PWM frequency: $\approx 20\text{ kHz}$ (above audible range, within L298N switching limits; e.g., $\text{TOP} = 255$, $\text{DIV} \approx 24.4$ at $125\text{ MHz}$ or scaled for `clock_get_hz(clk_sys)`).
     - **Bridge Direction Flip Protection:** In `motor_control()`, whenever `forward != dir_forward`, always zero the PWM (`pwm_set_gpio_level(pin, 0)`) and wait `sleep_ms(1)` before flipping `IN1`/`IN2` to prevent shoot-through / electrical spikes. The application layer should also command a stop before reversing.

---

## 6. Official File Structure for Milestone 2 (`MS_02`)

There are **two views** of the file structure to keep in mind:
1. **Your Local Working Folder (`MS_02_Team_49`)** — where we write and compile the code in VS Code.
2. **Your Final GitHub Submission Folder (`MS_02`)** — the exact layout the TAs require in the PDF on page 4.

### 6.1 Local Workspace Structure (`MS_02_Team_49/`)
To match the exact submission rule ("a single folder containing the developed C/C++ code as well as the accompanying `CMakeLists.txt` file"), it is best to keep all `.c`, `.h`, and `CMakeLists.txt` flat inside our project root (or inside `MS_02_Team_49_Code/`):

```text
MS_02_Team_49/
├── claude.md                   # Project notes, wiring guide & context (not submitted)
├── docs/                       # Course PDFs (not submitted)
├── MS_02_Prompts.txt           # Prompts used during coding/debugging
├── MS_02_Team_49_Diagram.slx   # MATLAB Stateflow diagram
├── MS_02_Team_49_Video.mp4     # 2-minute hardware demo video
│
├── CMakeLists.txt              # Tells Pico SDK how to compile all .c files below
├── main.c                      # Application layer: tests all sensors (on LCD + LEDs) & actuators
│
├── cap_touch_sensor.h          # [Sensor 1] Capacitive Touch Orb (Bio-Auth) interface
├── cap_touch_sensor.c          # [Sensor 1] Capacitive Touch Orb implementation
├── limit_switch.h              # [Sensor 2] Maze End Limit Switch interface
├── limit_switch.c              # [Sensor 2] Maze End Limit Switch implementation
├── button_driver.h             # [Sensor 3] Reset Pushbutton interface
├── button_driver.c             # [Sensor 3] Reset Pushbutton implementation
│
├── lcd_driver.h                # [Display]  16x2 LCD Display interface (for Sensor Verification)
├── lcd_driver.c                # [Display]  16x2 LCD Display implementation
├── rgb_led_driver.h            # [Actuator 1] RGB Status LED interface
├── rgb_led_driver.c            # [Actuator 1] RGB Status LED implementation
├── buzzer_driver.h             # [Actuator 2] Warning Buzzer interface
├── buzzer_driver.c             # [Actuator 2] Warning Buzzer implementation
├── motor_driver.h              # [Actuator 3] 2x DC Motors (L298N H-Bridge) interface
├── motor_driver.c              # [Actuator 3] 2x DC Motors (L298N H-Bridge) implementation
├── electromagnet_driver.h      # [Actuator 4a] Electromagnet (Reward Drop) interface
├── electromagnet_driver.c      # [Actuator 4a] Electromagnet (Reward Drop) implementation
├── servo_driver.h              # [Actuator 4b] Servo Motor (Reward Box) interface
└── servo_driver.c              # [Actuator 4b] Servo Motor (Reward Box) implementation
```

### 7. Complete Beginner-Friendly Pinout & Wiring Guide (Pico 2 W)

### 7.1 Crucial Concept: "GP Number" vs. "Physical Pin Number"
On the Raspberry Pi Pico 2 W, there are **40 physical metal legs (pins)** numbered `1` to `40` counter-clockwise around the board.
- **In C Code (`#define`):** We ALWAYS use the **`GP` number** (e.g., `GP14` means write `14` in code).
- **On the Breadboard (Wiring):** You count the physical leg (or read the label on the bottom of the Pico). For example, `GP14` is on **Physical Pin 19**.

### 7.2 The Power & Ground Rails (Read Before Connecting Anything!)
Your Pico 2 W has two different voltage output pins and several Ground (`GND`) pins:
1. **`3V3(OUT)` (Physical Pin 36):** Outputs **3.3 Volts**.
   - **Rule:** Connect ALL sensors (Capacitive Touch Orb, Limit Switch) here so they only send **3.3V** back to the Pico's inputs.
2. **`VBUS` (Physical Pin 40):** Outputs **5 Volts** directly from your USB cable.
   - **Rule:** Use `VBUS` ONLY to power 5V output devices that need 5V to shine/move (like your **16x2 LCD `VCC`/`BLA`** or a **Servo Motor**), as long as those devices never send a 5V signal back into a Pico GPIO pin!
3. **`GND` (Physical Pins 3, 8, 13, 18, 23, 28, 33, 38):** Ground ($0\text{ V}$).
   - **Rule:** All grounds in your circuit (Pico `GND`, Battery `-` negative wire on L298N, LCD `GND`, Sensor `GND`s) **MUST be connected together** on the breadboard's negative (`-`) rail. This is called **Common Ground**.

---

### 7.3 Master Pinout Table for Team 49 (`MS_02_Team_49`)

Updated to match your team's exact GPIO assignments from WhatsApp:
- **`GP0`:** I2C0 `SDA` (Display)
- **`GP1`:** I2C0 `SCL` (Display)
- **`GP2`:** Left motor forward input (L298N)
- **`GP5`:** Left motor reverse input (L298N)
- **`GP4`:** Right motor forward input (L298N)
- **`GP3`:** Right motor reverse input (L298N)
- **`GP6`:** Buzzer (2-leg passive piezo, driven with a ~2 kHz PWM tone)
- **`GP7, GP8, GP9`:** LEDs (RGB LED: Red=`GP7`, Green=`GP8`, Blue=`GP9`)
- **`GP15`:** Capacitive Touch Sensor (Orb)

| Subsystem / Component | Component Pin Label | Pico `GP` Number (Used in Code) | Pico Physical Leg (1–40) | PWM Slice / Peripheral | What to Connect & Beginner Wiring Notes |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **1. I2C Display (LCD / 7-Seg)** | `SDA`<br>`SCL`<br>`VCC`<br>`GND` | **`GP0`**<br>**`GP1`**<br>—<br>— | **Pin 1**<br>**Pin 2**<br>Pin 40 (`VBUS` 5V)<br>Any `GND` | `I2C0 SDA`<br>`I2C0 SCL` | Matches your `gp0: sda`, `gp1: scl` wiring! |
| **2. L298N H-Bridge (Left Motor)** | Forward input<br>Reverse input<br>`ENA` *(Optional PWM)* | **`GP2`**<br>**`GP5`**<br>**`GP10`** | **Pin 4**<br>**Pin 7**<br>**Pin 14** | `1 kHz` PWM (Slice 1A)<br>`1 kHz` PWM (Slice 2B)<br>**Slice 5A (`20 kHz` PWM)** | As actually wired on the car, the left motor's two inputs are `GP2` + `GP5` (not `GP2` + `GP3`). Works with `ENA` jumper ON or wired to `GP10`. |
| **3. L298N H-Bridge (Right Motor)** | Forward input<br>Reverse input<br>`ENB` *(Optional PWM)* | **`GP4`**<br>**`GP3`**<br>**`GP11`** | **Pin 6**<br>**Pin 5**<br>**Pin 15** | `1 kHz` PWM (Slice 2A)<br>`1 kHz` PWM (Slice 1B)<br>**Slice 5B (`20 kHz` PWM)** | The right motor's two inputs are `GP4` + `GP3`. If "turn left" pivots right, swap the left/right pin sets in `motor_driver.h`. |
| **4. Warning Buzzer** (2-leg passive piezo) | Leg 1<br>Leg 2 | **`GP6`**<br>— | **Pin 9**<br>Any `GND` | **Slice 3A (`~2 kHz` PWM tone)** | A passive buzzer is silent on a steady HIGH; the driver plays a 50% duty tone instead. |
| **5. LEDs / RGB LED** | `LED 1 / Red`<br>`LED 2 / Green`<br>`LED 3 / Blue`<br>`Common GND` | **`GP7`**<br>**`GP8`**<br>**`GP9`**<br>— | **Pin 10**<br>**Pin 11**<br>**Pin 12**<br>Any `GND` | Digital Outputs | Matches `LEDs: gp7, 8, 9`! |
| **6. Capacitive Touch Sensor** | `I/O` (or `SIG`/`OUT`)<br>`VCC`<br>`GND` | **`GP15`**<br>—<br>— | **Pin 20**<br>Pin 36 (`3V3`)<br>Any `GND` | Digital Input (`SIO`) | Matches `gp15: touch sensor`! Power from `3V3`. |
| **7. Reward Servo Motor** (SG90) | Orange/Yellow (`SIG`)<br>Red (`VCC`)<br>Brown/Black (`GND`) | **`GP17`**<br>—<br>— | **Pin 22**<br>Pin 40 (`VBUS` 5V)<br>Any `GND` | **Slice 0B (`50 Hz` PWM)** | Moved to `GP17` so `GP15` is dedicated to Touch Sensor and `GP16` to the Limit Switch. |
| **8. Maze End Limit Switch** | `NO` (Normally Open)<br>`COM` (Common) | **`GP16`**<br>— | **Pin 21**<br>Any `GND` | Digital Input + Pull-Up | Uses internal pull-up resistor in code (`gpio_pull_up`). |
| **9. Reset Pushbutton** | Leg 2<br>Leg 1 | **`GP28`**<br>— | **Pin 34**<br>Any `GND` | Digital Input + Pull-Up | One leg to `GND`, other leg to `GP28`. |
| **10. Electromagnet Relay** | `IN` / `SIG`<br>`VCC`<br>`GND` | **`GP21`**<br>—<br>— | **Pin 27**<br>Pin 36 (`3V3(OUT)`)<br>Any `GND` | Digital Output (Active-LOW) | Active-LOW relay powered from `3V3(OUT)` so `GP21 = HIGH (3.3V)` turns Green LED 100% OFF and `GP21 = LOW (0V)` turns Green LED ON + closes `COM`/`NO`. |

---

### 7.4 How to Wire Your 4-Pin I2C Display (`GP0` & `GP1`)

| I2C Pin Label | Connect To on Pico | Physical Leg on Pico | Why? |
| :---: | :--- | :---: | :--- |
| **`GND`** | Any Pico **`GND`** (Breadboard `-` rail) | Pin **38** (or 3, 8, 13, 18, 23, 28) | Ground ($0\text{ V}$) |
| **`VCC`** | Pico **`VBUS` (5V)** | Pin **40** | Powers the LCD screen and blue backlight brightly |
| **`SDA`** | Pico **`GP0` (`I2C0 SDA`)** | Pin **1** (Top-left corner!) | I2C Data line |
| **`SCL`** | Pico **`GP1` (`I2C0 SCL`)** | Pin **2** (2nd pin down on top-left!) | I2C Clock line |

> **Beginner Tip for the Blue Contrast Screw on the Back:**
> On the black `HW-61` board in your photo, there is a **blue square with a metal cross screw**. That is the **contrast knob**!
> When you power on the LCD for the first time, if the blue screen lights up but you see **no letters** (or only solid white boxes), gently turn that blue screw left or right with a small screwdriver until the text appears crisp and clear!
> *(Also make sure the tiny black plastic cap stays on the 2 pins labeled `LED` on the side of the black board—yours already has it installed, which keeps the backlight turned ON).*

---

## 8. MATLAB Stateflow Model Blueprint (`MS_02_Team_49_Diagram.slx`)

For Deliverable 2 (**Modeling Task**), your MATLAB Stateflow chart must explicitly show **Concurrency**, **Orthogonality**, **Broadcasting**, and **Hierarchy**. Here is the exact architecture to draw in Stateflow:

### 8.1 Top-Level Orthogonal (Parallel `AND`) Superstates (Demonstrates *Concurrency* & *Orthogonality*)
Draw the top-level chart split into **4 dashed parallel (`AND`) regions** running at the same time:

1. **`Region 1: Bio_Authentication_Monitor` (Parallel `AND` State)**
   - Continuously checks `orb_sensor`.
   - **Substates (Hierarchy):**
     - `Orb_Inactive`: Entry sets `RGB = RED`; on transition from `Orb_Active`, enters `Warning_Buzzer_On` (`buzzer = 1`) for `after(3, sec)` then `Warning_Buzzer_Off` (`buzzer = 0`), and **broadcasts** event `send(EV_AUTH_LOST)`.
     - `Orb_Active`: Entry sets `RGB = GREEN`, `buzzer = 0`, and **broadcasts** event `send(EV_AUTH_OK)`.

2. **`Region 2: Game_And_Mobility_Controller` (Parallel `AND` State)**
   - **Substates (Hierarchy):**
     - **`Phase1_Keypad_Lock`** (Initial State):
       - Waits for `start_pressed`.
       - If `code == 4915` $\rightarrow$ transitions to superstate **`Active_Maze_Navigation`** and broadcasts `send(EV_MAZE_UNLOCKED)`.
       - If `code != 4915` $\rightarrow$ stays in `Access_Denied` (`ui_msg = "CODE INVALID: ACCESS DENIED"`).
     - **`Active_Maze_Navigation` (Hierarchical Superstate):**
       - Guarded by bio-authentication (`in(Bio_Authentication_Monitor.Orb_Active)`).
       - Contains child states:
         - `Idle_Ready`: Waits for directional arrow (`cmd_dir`). If `Orb_Inactive`, displays `"AUTHENTICATION FAILED..."`. If `Orb_Active`, transitions to `Executing_Step`.
         - `Executing_Step`: Drives motors (`motor_left`, `motor_right`) for 1 grid step and updates `virtual_cell`. When step finishes, **broadcasts** `send(EV_STEP_COMPLETED)` and transitions to `Wait_Vision_Check`.
         - `Wait_Vision_Check`: Waits for broadcast event from Region 3 (`EV_VISION_SYNCED`, `EV_VISION_DESYNC`, or `EV_CAR_HIDDEN`).
         - `Desync_Pause`: Snaps `virtual_cell = camera_cell`, pauses movement for `after(1, sec)`, then returns to `Idle_Ready`.
         - `Marker_Lost_Pause`: Pauses movement until `marker_visible == true`.
     - **`Phase4_Endgame_Reward` (Hierarchical Superstate):**
       - Entered when `limit_switch == 1 && camera_cell == END_CELL` (or on broadcast `EV_ENDGAME_VERIFIED`).
       - Child states:
         - `Stop_And_Release`: Stops motors, sets `RGB = BLUE`, deactivates `electromagnet = 0` (and/or rotates `servo = 90` for `after(2, sec)`).
         - `Step_Back_Reveal`: Moves car 1 step backward (`motor_reverse`) to reveal the dropped reward plate.
         - `Victory_Complete`: Displays `"You have successfully completed the maze!"`.
     - **Global Reset Transition:** From `Active_Maze_Navigation` or `Phase4_Endgame_Reward`, when `reset_button == 1` (broadcast `EV_RESET`), re-energizes `electromagnet = 1`, resets `virtual_cell = START_CELL`, and returns to `Phase1_Keypad_Lock`.

3. **`Region 3: Vision_Verification_AI` (Parallel `AND` State)**
   - Listens for broadcasted event `EV_STEP_COMPLETED` from Region 2.
   - **Substates (Hierarchy):**
     - `Vision_Idle`: Waiting for `EV_STEP_COMPLETED`.
     - `Evaluating_ArUco`:
       - If `!marker_visible` $\rightarrow$ `ui_status = "car NOT VISIBLE"`, **broadcasts** `send(EV_CAR_HIDDEN)`.
       - Else if `camera_cell != virtual_cell` $\rightarrow$ `ui_status = "DESYNC DETECTED"`, **broadcasts** `send(EV_VISION_DESYNC)`.
       - Else if `camera_cell == END_CELL && limit_switch == 1` $\rightarrow$ **broadcasts** `send(EV_ENDGAME_VERIFIED)`.
       - Else (`camera_cell == virtual_cell`) $\rightarrow$ `ui_status = "SYNCED"`, **broadcasts** `send(EV_VISION_SYNCED)`.

4. **`Region 4: Hardware_Display_Feedback` (Parallel `AND` State)**
   - Updates the Web UI / 16x2 LCD messages based on broadcasted events (`EV_AUTH_OK`, `EV_AUTH_LOST`, `EV_VISION_SYNCED`, `EV_VISION_DESYNC`, `EV_ENDGAME_VERIFIED`, `EV_RESET`).

### 8.2 Summary of Where the 4 Required Concepts Appear (For Your Video Narration)
- **Concurrency:** All 4 dashed `AND` regions (`Bio_Auth_Gating`, `Maze_And_Mobility_Controller`, `Vision_Position_Verification_AI`, `Display_And_UI_Feedback`) execute simultaneously.
- **Orthogonality:** The Capacitive Orb authentication state machine (`Orb_Active` / `Orb_Inactive`) is completely independent from the car's navigation state machine, avoiding state explosion.
- **Broadcasting:** Events like `EV_STEP_DONE`, `EV_DESYNC`, `EV_AUTH_LOST`, and `EV_ENDGAME` are broadcast from one parallel region to trigger transitions in another.
- **Hierarchy:** Superstates like `Active_Gameplay` (containing `Idle_Ready`, `Executing_Step`, `Wait_Vision_Verify`, `Desync_Recovery`) and `Phase4_Endgame_Reward` (containing `Release_Reward`, `Step_Back_Reveal`, `Maze_Completed`) group related substates cleanly and share a single high-level `EV_RESET` transition back to `Phase1_Keypad_Lock`.

### 8.3 How to Generate `MS_02_Team_49_Diagram.slx` Automatically in 5 Seconds
We have created an automated MATLAB script [create_stateflow_diagram.m](file:///c:/Users/Zeyad%20Elsawi/Desktop/Embedded/MS_02_Team_49/create_stateflow_diagram.m) in `MS_02_Team_49/`:
1. Open **MATLAB** (or **MATLAB Online** at https://matlab.mathworks.com with your university account).
2. Open `create_stateflow_diagram.m` and press **Run**.
3. It automatically builds the entire Simulink + Stateflow model with all 4 parallel regions, hierarchical superstates, inputs/outputs, and broadcast events, and saves both **`MS_02_Team_49_Diagram.slx`** and **`MS_02_Team_t_Diagram.slx`**!

---

## 9. 2-Minute Video Narration Script (`MS_02_Team_49_Video.mp4`)

The Milestone 2 PDF states:
> *"1. A 2-minute video to demonstrate the working components, both sensors and actuators. You are not required to have the system in a complete state in this milestone. (please narrate and comment on the results). Name the video (`MS_02_Team_t_Video.mp4`)."*

Here is a step-by-step script you can follow while recording your 2-minute video:

1. **[0:00 – 0:20] Introduction & Architecture:**
   - *"Hello, we are Team 49 presenting Milestone 2 for Project 3: Logic Grid Car on the Raspberry Pi Pico 2 W. We implemented a modular 3-layer HAL driver architecture where each sensor and actuator has its own `.h` and `.c` driver file pair."*
2. **[0:20 – 0:55] Sensor Verification (LCD Option B + LED Option A):**
   - **Touch Sensor (`GP15`) + RGB LED (`GP7, GP8, GP9`) + Buzzer (`GP6`):**
     - Place your finger on the **Capacitive Touch Sensor (`GP15`)**: *"When we touch the Capacitive Orb sensor, our `cap_touch_sensor` driver reads active, the I2C LCD (`GP0/GP1`) updates Row 0 to `O:ON`, and the RGB LED turns Green."*
     - Remove your finger: *"When we remove our hand, the LCD updates to `O:OFF`, the RGB LED turns Red, and the Buzzer on `GP6` sounds for 3 seconds as an authentication-loss warning."*
   - **Limit Switch (`GP16`) & Reset Button (`GP28`):**
     - Press and hold the **Limit Switch (`GP16`)**: *"When the car hits the Maze End Limit Switch, the LCD shows `L:HIT`, the RGB LED turns Blue, the motors immediately stop, the solenoid opens for as long as the switch is held, and the reward servo rotates to 90 degrees for 2 seconds, then returns to 0."*
     - Release the **Limit Switch**: *"Releasing the switch de-energizes the solenoid again. The solenoid only follows the limit switch; it is independent of the touch sensor."*
     - Press the **Reset Button (`GP28`)**: *"Pressing the Reset button shows `R:1` on the LCD, returns the servo to 0 degrees, and restarts the test sequence."*
3. **[0:55 – 1:35] Actuator Verification (Dummy Control & Performance Variation):**
   - Point to the **2WD Car Motors (`GP2`–`GP5` on L298N)**, **Servo (`GP17`)**, and **Solenoid Relay (`GP21`)**:
   - *"While the touch sensor is held, our `main.c` verification loop steps the motors every 2.5 seconds and shows the current stage on Row 1 of the LCD: forward at 100% speed, stop, reverse at 50% speed with 1 ms dead-time protection before the direction flip, then pivot left and pivot right at 100% speed. The servo and solenoid are driven by the limit switch, which we showed a moment ago."*
## 10. Hardware Test Suite & Troubleshooting Guide (Pass / Fail Checklist)

### 10.1 Method 1: Zero-Wiring USB Serial Test (Test Pico Alone First)
1. Hold **`BOOTSEL`** on your Pico while plugging the USB cable into your laptop.
2. Copy `build/ms_02_team_49.uf2` onto the `RP2350` / `RPI-RP2` USB drive.
3. **Pass Check 1:** The **onboard green LED** on the Pico turns solid ON.
4. **Pass Check 2:** Open the **Serial Monitor** (`115200` baud, or run `.\monitor.ps1`). You will see a `[LCD] Found PCF8574T...` line, a `[DIAG]` line every second with the raw touch/limit/reset pin levels, and, while the touch sensor is held, one `[Actuator Test]` line every `2.5 seconds` (`Motors Forward 255...`, `Motors STOP`, `Motors Reverse 128...`, `Car Turn Left (255 = 100%)`, etc.).

### 10.2 Method 2: Component-by-Component Hardware Test Cases
*(Always unplug the USB cable while adding/changing wires!)*

| Test Case | Components Under Test | Pins Under Test | Action to Perform | Expected Pass Result |
| :---: | :--- | :--- | :--- | :--- |
| **TC-01** | **RGB LED + Touch Sensor + Buzzer** | `GP7` (R), `GP8` (G), `GP9` (B), `GP15` (Touch), `GP6` (Buzzer) | 1. Leave touch sensor untouched.<br>2. Touch the sensor with your finger.<br>3. Remove your finger. | 1. **Red LED (`GP7`)** is ON.<br>2. **Green LED (`GP8`)** turns ON immediately (Red turns OFF).<br>3. **Red LED (`GP7`)** turns ON and **Buzzer (`GP6`)** beeps for **3.0 seconds**, then stops automatically. |
| **TC-02** | **I2C 1602 LCD Display** | `GP0` (`SDA`), `GP1` (`SCL`), `VBUS` (5V), `GND` | 1. Plug in USB.<br>2. Touch `GP15`, click `GP16`, press `GP28`. | 1. Shows `"Team 49 - MS_02"` / `"Logic Grid Car"` for 1.5s.<br>2. Row 0 updates live: `O:OFF L:CLR R:0` $\rightarrow$ `O:ON`, `L:HIT`, `R:1`.<br>3. Row 1 updates every 2.5s with the active motor/servo/magnet stage. |
| **TC-03** | **L298N H-Bridge + 2x DC Motors** | Left `GP2` (fwd) / `GP5` (rev), Right `GP4` (fwd) / `GP3` (rev), Optional PWM `GP10`/`GP11` | Elevate the car wheels off the table, **hold the touch sensor**, and watch the 2.5s stages cycle (Stages 0–7). Releasing the touch sensor stops the motors. | **Stage 0:** Both wheels Forward (100%).<br>**Stage 1:** Both Stop.<br>**Stage 2:** Both Reverse (50%).<br>**Stage 3:** Both Stop.<br>**Stage 4:** Pivot Left (100%), wheels spin opposite ways.<br>**Stage 5:** Both Stop.<br>**Stage 6:** Pivot Right (100%).<br>**Stage 7:** Stop + short beep. |
| **TC-04** | **Limit Switch + Servo + Solenoid Relay** | `GP16` (Limit), `GP17` (Servo), `GP21` (Relay) | Click and hold the **Limit Switch (`GP16`)** lever, then release it. Works with or without the touch sensor. | 1. **Blue LED (`GP9`)** turns ON.<br>2. Motors immediately **STOP**.<br>3. Relay (`GP21`) clicks and the solenoid **opens** (energized) while the switch is held.<br>4. Servo (`GP17`) rotates to **$90^\circ$**, then returns to **$0^\circ$** after 2 s.<br>5. LCD Row 1 shows `"WIN! SOL1 SRV:90"`, then `"WIN! SOL1 SRV:0"`.<br>6. On release, the solenoid de-energizes (released). |
| **TC-05** | **Reset Pushbutton** | `GP28` (Reset Button) | Press the **Reset Pushbutton (`GP28`)**. | 1. Buzzer gives a short $80\text{ ms}$ confirmation beep.<br>2. Servo (`GP17`) returns to **$0^\circ$**.<br>3. The solenoid is **not** changed by Reset.<br>4. LCD Row 1 shows `"RESET -> START!"` and sequence restarts at Stage 0. |

### 10.3 Quick Troubleshooting Cheat Sheet (If Something Doesn't Work First Try)
1. **LCD lights up blue, but shows no letters (or solid white blocks):**
   - Use a small screwdriver to gently turn the **blue potentiometer screw** on the black `HW-61` board on the back of the LCD until the letters appear.
   - Double-check that `SDA` is on **`GP0` (Physical Pin 1)** and `SCL` is on **`GP1` (Physical Pin 2)**.
2. **Motors don't spin even though the L298N red power LED is ON:**
   - Check **Common Ground**: make sure there is a jumper wire connecting the **L298N `GND` screw terminal** to a **Pico `GND` pin**! Without Common Ground, the L298N cannot read the Pico's `GP2–GP5` signals.
   - Check the **`ENA` and `ENB` jumpers** on the L298N: either keep the two black plastic jumpers plugged onto `ENA` and `ENB`, OR connect `ENA` to `GP10` (Pin 14) and `ENB` to `GP11` (Pin 15).
3. **One wheel spins backward when it should spin forward:**
   - Simply swap the two motor wires (`OUT1`/`OUT2` or `OUT3`/`OUT4`) for that wheel on the blue screw terminals of the L298N!
   - **Forward/backward work but the pivot stages don't move either wheel (even lifted):** each motor's two inputs are paired differently from `motor_driver.h`, so a turn drives both inputs of a motor to the same level (brake). Fix the pairing in `motor_driver.h` (currently `GP2`+`GP5` and `GP4`+`GP3`).
   - **To check each wheel on its own:** set `MOTOR_TEST_ONLY` to `1` in `main.c`, rebuild, and watch `LEFT FWD` / `LEFT REV` / `RIGHT FWD` / `RIGHT REV`. Set it back to `0` afterwards.
4. **RGB LED colors are inverted (e.g., turns OFF when it should be ON):**
   - That means your RGB LED is Common-Anode instead of Common-Cathode. Just open `MS_02_Team_t_Code/rgb_led_driver.c` and change `#define RGB_ACTIVE_HIGH 1` to `0`!
5. **Relay clicks OFF when it should click ON:**
   - Open `MS_02_Team_t_Code/electromagnet_driver.c` and change `#define RELAY_ON_LEVEL 1` to `0`!






## 11. Solenoid (JF-0530B) & Servo Rule Update
- Electromagnet is a **JF-0530B push/pull solenoid, 12 V, ~1 A, 10 mm stroke**. Wire via relay (COM/NO) with its own 12 V supply, common GND, and a 1N4007 flyback diode across the coil. See comment in electromagnet_driver.h.
- **Servo moves ONLY when the limit switch is pressed** (90 deg for 2 s, then back to 0 deg automatically). Also returns to 0 deg on Reset. Test stages never move it.
- **Solenoid follows the limit switch ONLY:** energized (open) while the switch is held, released the rest of the time (including at boot). It is independent of the touch sensor, the actuator stages, and the Reset button. To test it alone, set `SOLENOID_TEST_ONLY` to `1` in `main.c`.
