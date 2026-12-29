<div align="center">

<img src="MS_03/MS_03_Team_49_Code/laptop_web/static/defender_hero.jpg" alt="Team 49 — Metallic Racing Green Defender 90 Logic Grid Car" width="86%" />

# 🚙 DEFENDER · LOGIC GRID 49

### **Vision-Verified Autonomous Maze Rover · FreeRTOS on RP2350 · PS4 DualShock Cockpit**

[![Platform](https://img.shields.io/badge/MCU-Raspberry_Pi_Pico_2_W_(RP2350)-286145?style=for-the-badge&logo=raspberrypi&logoColor=white)](MS_03/MS_03_Team_49_Code/app/main.c)
[![RTOS](https://img.shields.io/badge/Kernel-FreeRTOS_Preemptive_RM-111418?style=for-the-badge)](MS_03/MS_03_Team_49_Code/tasks/RM_ANALYSIS.md)
[![Vision](https://img.shields.io/badge/AI_Vision-OpenCV_ArUco_4x4-1f242b?style=for-the-badge&logo=opencv&logoColor=white)](MS_03/MS_03_Team_49_Code/laptop_vision/vision_tracker.py)
[![Controller](https://img.shields.io/badge/Gamepad-PS4_DualShock_4_Ready-003791?style=for-the-badge&logo=playstation&logoColor=white)](#-ps4-dualshock-4-controller-integration)
[![Tests](https://img.shields.io/badge/Tests-262%2F262_Passing-2ea043?style=for-the-badge)](MS_03/MS_03_Team_49_Code/tasks/test_host/test_integration.c)

<br />

**[🌐 Try the Live Demo](https://raw.githack.com/Zeyad-elsawi/CSEN701_W26_Team_49/main/MS_03/demo/index.html)** &nbsp;·&nbsp;
**[🎬 Live PS4 Demo](#-live-in-action--ps4-controller-demo)** &nbsp;·&nbsp;
**[🏗️ Architecture](#%EF%B8%8F-end-to-end-system-architecture)** &nbsp;·&nbsp;
**[🎮 PS4 Controls](#-ps4-dualshock-4-controller-integration)** &nbsp;·&nbsp;
**[🔄 Statechart](#-supervisor-state-machine--lifo-auto-return)** &nbsp;·&nbsp;
**[⚡ FreeRTOS](#-freertos-rate-monotonic-scheduling--ipc)** &nbsp;·&nbsp;
**[🔌 Wiring](#-hardware-pinout-matrix-raspberry-pi-pico-2-w)** &nbsp;·&nbsp;
**[🚀 Quick Start](#-quick-start--execution-modes)**

<br />

<table>
  <tr>
    <td align="center" width="25%"><h3>🧠 6 Tasks</h3><sub>FreeRTOS Preemptive RM<br />150 MHz RP2350</sub></td>
    <td align="center" width="25%"><h3>⚡ &lt; 10 ms</h3><sub>Hardware Safety Cutoff<br /><code>BIT_MOTION_ABORT</code></sub></td>
    <td align="center" width="25%"><h3>📊 44.9% CPU</h3><sub>vs. 72.4% RM Bound<br />27.5% Safety Margin</sub></td>
    <td align="center" width="25%"><h3>✅ 262 / 262</h3><sub>Automated C, RTOS &amp;<br />Flask Mock Checks</sub></td>
  </tr>
</table>

<sub><b>German University in Cairo (GUC) · CSEN 701 Embedded Systems Architecture · Team 49</b></sub>

</div>

---

## 🌐 Interactive Web Demo — Drive the Defender in Your Browser

<div align="center">

[![Launch Live Demo](https://img.shields.io/badge/▶_LAUNCH_LIVE_DEMO-Click_to_Drive_the_Defender-2ea043?style=for-the-badge&logo=googlechrome&logoColor=white)](https://raw.githack.com/Zeyad-elsawi/CSEN701_W26_Team_49/main/MS_03/demo/index.html)

</div>

| Step | What to do in the demo |
| :---: | :--- |
| **1** | Click **`▶ auto-demo tour`** to watch the car unlock, solve the maze, hit the limit switch, win, and auto-return |
| **2** | Or click **`🔑 pin: 4915`** (or type it) and drive yourself with the on-screen D-Pad, Arrow keys, `Q` / `E` trims, or a **PS4 controller** (`🎮 controller: on`) |
| **3** | Try the walls, the Orb toggle, and the simulation panel (force desync, hide marker, press limit) |

> [!NOTE]
> This is a **fully in-browser simulation** of the exact production UI (same `app.js` / `style.css`) with a JavaScript stand-in for the Pico, so no hardware, Python, or install is needed. Source: [`MS_03/demo/`](MS_03/demo/).

---

## 🎬 Live in Action — PS4 Controller Demo

<table align="center">
  <tr>
    <td align="center" width="62%">
      <img src="MS_03/media/ps4_live_run.gif" alt="Live PS4 DualShock 4 maze navigation with Defender SV OCTA cockpit and ArUco camera" height="330" />
      <br /><br />
      <b>🎮 Full PS4 Maze Navigation (Live Evaluation Floor)</b><br />
      <sub>Analog driving from <code>START (2,1)</code> around the foam wall into <code>REWARD (0,0)</code> with live SV OCTA cockpit HUD &amp; overhead ArUco tracking in the background</sub>
    </td>
    <td align="center" width="38%">
      <img src="MS_03/media/ps4_precision_control.gif" alt="Standing pilot using PS4 DualShock 4 precision pivots and L1/R1 micro-trims" height="330" />
      <br /><br />
      <b>🕹️ Precision Turns &amp; Micro-Trimming</b><br />
      <sub>Real-time <code>90°</code> pivots and <code>L1 / R1</code> <code>~15%</code> low-PWM alignment trims with the glowing DualShock 4</sub>
    </td>
  </tr>
</table>

> [!IMPORTANT]
> **Full Narrated System Demo Video:** Located inside the **`MS_03/`** folder at **[`MS_03/MS_03_Team_49_Video.mp4`](MS_03/MS_03_Team_49_Video.mp4)**

| Milestone 3 Deliverable | Location in `MS_03/` | Highlights |
| :--- | :--- | :--- |
| 🎥 **Full Demo Video** | [`MS_03/MS_03_Team_49_Video.mp4`](MS_03/MS_03_Team_49_Video.mp4) | Complete run: PIN vault, Orb auth, ArUco sync, PS4 driving, reward drop & LIFO return |
| 💻 **MS_03 Codebase** | [`MS_03/MS_03_Team_49_Code/`](MS_03/MS_03_Team_49_Code/) | C11 FreeRTOS firmware, 9 HAL drivers, OpenCV ArUco tracker, Flask SV OCTA Web HMI |
| ⚡ **Compiled Firmware** | [`MS_03/build/ms_03_team_49.uf2`](MS_03/build/ms_03_team_49.uf2) | Flash-ready `pico2_w` binary (`150 MHz`, dual USB-CDC + Wi-Fi TCP `:4242`) |
| 📊 **Stateflow Chart** | [`MS_03/MS_03_Team_49_Diagram.slx`](MS_03/MS_03_Team_49_Diagram.slx) | Validated Simulink/Stateflow diagram (6 parallel RTOS regions & 8 queues) |
| 🖼️ **Exhibition Poster** | [`MS_03/Poster — Logic Grid Car (Team 49).png`](MS_03/Poster%20%E2%80%94%20Logic%20Grid%20Car%20(Team%2049).png) | High-resolution architecture, hardware wiring & statechart showcase |
| 🏎️ **3D Defender Body** | [`MS_03/ms03_3D_printed _carbody.stl`](MS_03/ms03_3D_printed%20_carbody.stl) | Custom 3D-printed Metallic Racing Green Land Rover Defender 90 shell |

<details>
<summary><b>🖼️ Click to expand High-Resolution Team 49 System Poster</b></summary>
<br />
<div align="center">
  <img src="MS_03/Poster%20%E2%80%94%20Logic%20Grid%20Car%20(Team%2049).png" alt="Team 49 Logic Grid Car Poster" width="94%" />
</div>
</details>

---

## 🎮 PS4 DualShock 4 Controller Integration

<table align="center">
  <tr>
    <td width="32%" align="center">
      <img src="MS_03/MS_03_Team_49_Code/laptop_web/static/defender_wheel.png" alt="SV OCTA 3D Steering Wheel" width="225" />
      <br /><sub><b>SV OCTA 3D Cockpit Wheel</b><br />Synced live with PS4 stick &amp; paddles</sub>
    </td>
    <td width="68%">
      <table width="100%">
        <tr>
          <td align="center" width="33%"><b>1️⃣ Pair Controller</b><br /><sub>Connect DualShock 4 via USB or Bluetooth</sub></td>
          <td align="center" width="33%"><b>2️⃣ Enable Mode</b><br /><sub>Click <code>🎮 controller: on</code> in top HUD bar</sub></td>
          <td align="center" width="34%"><b>3️⃣ Drive &amp; Trim</b><br /><sub><code>✕</code> Orb · <code>Analog</code> Dirs · <code>L1/R1</code> Trim</sub></td>
        </tr>
      </table>
      <br />
      <ul>
        <li><b>Isolated Opt-In Safety:</b> Starts <code>OFF</code> by default — zero background polling until toggled <code>ON</code>.</li>
        <li><b>Single-Step Analog Latch:</b> Stick fires <b>1 exact step</b> at <code>|axis| &gt; 0.58</code> and latches until centered (<code>&lt; 0.28</code>).</li>
        <li><b>Zero-Desync Micro-Trims:</b> <code>L1</code> &amp; <code>R1</code> nudge heading by <code>~15%</code> at <code>200 PWM</code> without shifting logical grid state.</li>
        <li><b>Cockpit WebAudio SFX:</b> V8 starter ignition on <code>4915</code>, backup double-beeps, paddle clicks &amp; wall radar pings (<code>🔊 sfx: on/off</code>).</li>
      </ul>
    </td>
  </tr>
</table>

### 🕹️ PS4 Input → Web Gamepad API → Pico 2 W Pipeline

```mermaid
flowchart TD
    PAD["🎮 PS4 DualShock 4 (USB or Bluetooth)"]

    XBTN["✕ Cross Button (buttons[0] Edge)"]
    L1BTN["L1 Left Bumper (buttons[4] Edge)"]
    R1BTN["R1 Right Bumper (buttons[5] Edge)"]
    STICK["Analog Stick & D-Pad (Deadzone Latch 0.58 -> 0.28)"]

    PAD --> XBTN
    PAD --> L1BTN
    PAD --> R1BTN
    PAD --> STICK

    XBTN -->|"POST /api/orb"| ORBCMD["ORB 1 / ORB 0 · Green Armed vs Red + 3s Buzzer + Stop"]
    L1BTN -->|"POST /api/move (slight_left)"| NLCMD["NUDGE L · ~15% Left Micro-Trim (200 PWM, Pose Unchanged)"]
    R1BTN -->|"POST /api/move (slight_right)"| NRCMD["NUDGE R · ~15% Right Micro-Trim (200 PWM, Pose Unchanged)"]
    STICK -->|"POST /api/move (up/down/left/right)"| MVCMD["MOVE U / D / L / R · Full Step or 90 deg Pivot + LIFO Record"]
```

### 🎯 Complete PS4 Control Matrix

| PS4 Control | Input Trigger | Web API Payload | Contract A Frame | Physical Car Action |
| :--- | :--- | :--- | :--- | :--- |
| **`✕` (Cross)** | Rising-edge toggle | `POST /api/orb {"on": bool}` | `ORB 1` / `ORB 0` | Arms/Disarms Biometric Orb (**Green** = Go · **Red + 3s Buzzer + Abort** = Stop) |
| **`L1` Bumper** | Rising-edge pulse | `POST /api/move {"dir": "slight_left"}` | `NUDGE L` | **~15% Slight Left** micro-trim (`200 PWM`, grid cell & 90° heading unchanged) |
| **`R1` Bumper** | Rising-edge pulse | `POST /api/move {"dir": "slight_right"}` | `NUDGE R` | **~15% Slight Right** micro-trim (`200 PWM`, grid cell & 90° heading unchanged) |
| **Analog `▲` Up** | Latched (`ay < -0.58`) | `POST /api/move {"dir": "up"}` | `MOVE U` | **Forward 1 Cell** (`900 ms`, `L=195 / R=215 PWM`, wall & edge guarded) |
| **Analog `▼` Down** | Latched (`ay > +0.58`) | `POST /api/move {"dir": "down"}` | `MOVE D` | **Reverse 1 Cell** (`900 ms`, `L=195 / R=215 PWM`, wall & edge guarded) |
| **Analog `◀` Left** | Latched (`ax < -0.58`) | `POST /api/move {"dir": "left"}` | `MOVE L` | **Pivot 90° Left** (`950 ms @ 255 PWM`, heading `-90°`) |
| **Analog `▶` Right** | Latched (`ax > +0.58`) | `POST /api/move {"dir": "right"}` | `MOVE R` | **Pivot 90° Right** (`750 ms @ 255 PWM`, heading `+90°`) |

---

## 🏗️ End-to-End System Architecture

```mermaid
flowchart LR
    subgraph PILOT["🎮 Pilot & Vision Station (Laptop)"]
        direction TB
        PS4["PS4 DualShock 4 (Gamepad API)"]
        UI["Defender SV OCTA HMI (60 FPS + WebAudio)"]
        CAM["Overhead USB Webcam (ArUco 4x4)"]
        FLASK["Flask + Serial/TCP Bridge (app.py)"]

        PS4 -->|"✕ / L1 / R1 / Analog"| UI
        UI <-->|"REST + SSE (/api/stream)"| FLASK
        CAM -->|"Contract B: Pose + Heading"| FLASK
    end

    subgraph PICO["🧠 Raspberry Pi Pico 2 W (RP2350 · FreeRTOS 1 kHz)"]
        direction TB
        COMM["comm_task (P4) · Contract A Parser"]
        SUP["supervisor_task (P3) · 8-State + LIFO Stack"]
        SENS["sensor_task (P5) · 20 ms Debounced Poll"]
        MOT["motor_task (P6) · 10 ms Slice + Abort"]
        FB["feedback_task (P2) · Actuator Sequencer"]
        DISP["display_task (P1) · 500 ms Cached LCD"]

        COMM <-->|"xEventQueue / xTxQueue"| SUP
        SENS -->|"xEventQueue + xSysEvents"| SUP
        SENS -.->|"BIT_MOTION_ABORT (<10 ms)"| MOT
        SUP -->|"xMotorQueue"| MOT
        SUP -->|"xFeedbackQueue"| FB
        SUP -->|"xDisplayMailbox"| DISP
    end

    subgraph HW["⚙️ Layered HAL Drivers & Physical Hardware"]
        direction TB
        L298["L298N H-Bridge · 2x Geared Motors"]
        SENSE_HW["Limit Sw (GP16) · Touch Orb (GP15) · Reset (GP28)"]
        ACT_HW["Relay + 12V Solenoid (GP21) · Servo (GP17) · RGB + Buzzer"]
        LCD_HW["16x2 I2C LCD (0x27 · GP0/GP1)"]

        MOT --> L298
        SENSE_HW --> SENS
        FB --> ACT_HW
        DISP --> LCD_HW
    end

    FLASK <-->|"Contract A: USB 115200 / Wi-Fi :4242"| COMM
```

---

## 🔄 Supervisor State Machine & LIFO Auto-Return

```mermaid
stateDiagram-v2
    [*] --> SM_KEYPAD_LOCKED : Boot / RESET

    SM_KEYPAD_LOCKED --> SM_KEYPAD_LOCKED : Wrong PIN -> ERR CODE_INVALID
    SM_KEYPAD_LOCKED --> SM_READY : KEY 4915 -> OK KEY + Solenoid HOLD

    SM_READY --> SM_READY : Move while Orb=0 -> ERR AUTH_FAILED
    SM_READY --> SM_READY : Move into Wall/Edge -> ERR WALL_BLOCKED
    SM_READY --> SM_MOVING_STEP : Valid MOVE or NUDGE (Orb=1)

    SM_MOVING_STEP --> SM_READY : NUDGE Done (Pose Unchanged)
    SM_MOVING_STEP --> SM_WAIT_VISION : Step Done (Push Actual ran_ms to LIFO Stack)
    SM_MOVING_STEP --> SM_REWARD_SEQUENCE : Limit Switch + Camera at END (0,0)

    SM_WAIT_VISION --> SM_READY : Camera Matches -> STATUS SYNCED
    SM_WAIT_VISION --> SM_DESYNC_PAUSE : Camera Mismatch -> Snap Pose + STATUS DESYNC
    SM_WAIT_VISION --> SM_MARKER_LOST : LOST -> STATUS NOT_VISIBLE
    SM_WAIT_VISION --> SM_REWARD_SEQUENCE : Limit Switch + Camera at END (0,0)

    SM_DESYNC_PAUSE --> SM_READY : 1000 ms Timer Done
    SM_MARKER_LOST --> SM_READY : ArUco ID 0 Re-acquired

    SM_REWARD_SEQUENCE --> SM_WON : RGB Blue + Drop Plate + Servo 90 deg (2s) + 1 Step Back
    SM_WON --> SM_MOVING_STEP : AUTO_RESET (Pop & Invert LIFO Stack with 650 ms Pauses)
    SM_MOVING_STEP --> SM_KEYPAD_LOCKED : LIFO Stack Empty -> Back at START (2,1, West)
```

<table align="center">
  <tr>
    <td align="center" width="33%">
      <b>📼 1. Millisecond Recording</b><br />
      <sub>Every step (<code>MOVE</code> &amp; <code>NUDGE</code>) pushes its inverse + actual motor <code>ran_ms</code> onto <code>s_history[64]</code></sub>
    </td>
    <td align="center" width="33%">
      <b>➖ 2. Win Step-Back Deduction</b><br />
      <sub>Phase 4's automatic <code>900 ms</code> reveal reverse is deducted from the stack so it never double-reverses</sub>
    </td>
    <td align="center" width="34%">
      <b>⏪ 3. Asymmetric LIFO Replay</b><br />
      <sub>Pops in reverse with <code>650 ms</code> stops, <code>+15%</code> reverse boost &amp; <code>L90°/R90°</code> turn scaling back to <code>(2,1, West)</code></sub>
    </td>
  </tr>
</table>

---

## 🗺️ Tactical 3×2 Walled Arena & Trajectory

<table align="center">
  <tr>
    <td width="30%" align="center">
      <img src="MS_03/MS_03_Team_49_Code/laptop_web/static/defender_top.png" alt="Top-Down Defender Sprite" width="130" />
      <br /><sub><b>ArUco ID 0 Roof Actor</b><br />Live Homography Pose &amp; Heading</sub>
    </td>
    <td width="70%">

```text
   [ID 4]                         [ID 3]
     +--------------+==============+
     |    (0,0)     ‖    (0,1)     |   ‖ = Wall 2: blocks (0,0) <-> (0,1)
     | 🏁 REWARD    ‖              |   ═ = Wall 1: blocks (1,1) <-> (2,1)
     | [Limit Sw.]  ‖              |
     + - - - - - - -+- - - - - - - +   Arena : 100 cm x 70 cm Foam Board
     |    (1,0)     :    (1,1)     |   Grid  : 3 Rows x 2 Cols (~330 mm/cell)
     |      ▲       :              |   PIN   : 4915
     |      │       :              |
     + - - -│- - - -+==============+   Start : (2,1) facing WEST (◀ 270°)
     |    (2,0)     :    (2,1)     |   Route : FWD -> TURN R -> FWD -> FWD
     |      └───────◀── 🚙 START   |   Return: 1-Back -> REV -> TURN L -> REV
     +--------------+--------------+
   [ID 2]                         [ID 1]
```

</td>
  </tr>
</table>

---

## ⚡ FreeRTOS Rate-Monotonic Scheduling & IPC

### 🧵 Task Queues, Mutexes & `<10 ms` Safety Cutoff

```mermaid
flowchart LR
    TMR["⏲️ Tmr Svc (P7 · Timers)"]
    MOT["⚙️ motor_task (P6 · 10 ms)"]
    SEN["📡 sensor_task (P5 · 20 ms)"]
    COM["🔌 comm_task (P4 · 20 ms)"]
    SUP["🧭 supervisor_task (P3 · SM)"]
    FDB["🔔 feedback_task (P2 · Actuators)"]
    DSP["📟 display_task (P1 · 500 ms)"]

    EVQ[("xEventQueue (16)")]
    MOQ[("xMotorQueue (4)")]
    FBQ[("xFeedbackQueue (8)")]
    TXQ[("xTxQueue (16)")]
    MBX[("xDisplayMailbox (1)")]
    EVG{{"xSysEvents (ABORT + ORB)"}}

    TMR --> EVQ
    SEN --> EVQ
    COM --> EVQ
    MOT --> EVQ
    EVQ --> SUP

    SEN --> EVG
    COM --> EVG
    EVG -.->|"<= 10 ms Cutoff"| MOT

    SUP --> MOQ --> MOT
    SUP --> FBQ --> FDB
    SUP --> TXQ --> COM
    SUP --> MBX --> DSP
```

### 📊 CPU Utilization & Response-Time Schedulability (`n = 8`)

```mermaid
xychart-beta
    title "FreeRTOS Task CPU Utilization (%) — Total 44.9% vs 72.4% RM Bound"
    x-axis ["motor (P6)", "sensor (P5)", "comm (P4)", "supervisor (P3)", "feedback (P2)", "display (P1)"]
    y-axis "CPU Utilization (%)" 0 --> 25
    bar [10.0, 5.0, 10.0, 10.0, 1.0, 8.8]
```

```mermaid
xychart-beta
    title "FreeRTOS Stack Allocation per Task (4-Byte Words — 19.0 KB / 64 KB Heap)"
    x-axis ["Tmr Svc", "motor", "sensor", "comm", "supervisor", "feedback", "display", "stats"]
    y-axis "Stack Size (Words)" 0 --> 1200
    bar [512, 512, 384, 1024, 768, 384, 512, 512]
```

| Prio | Task | Period $p_i$ | WCET $e_i$ | Exact $R_i$ | Slack | Stack | Role |
| :---: | :--- | :---: | :---: | :---: | :---: | :---: | :--- |
| **7** | `Tmr Svc` | `1000 ms` | `0.05 ms` | `0.05 ms` | **99.9%** | `512 w` | One-shot `1s` desync, `2s` servo & `3s` buzzer timers |
| **6** | `motor_task` | `10 ms` | `1.00 ms` | `2.05 ms` | **79.5%** | `512 w` | Trimmed PWM steps/pivots + `<10 ms` `BIT_MOTION_ABORT` stop |
| **5** | `sensor_task` | `20 ms` | `1.00 ms` | `3.05 ms` | **84.8%** | `384 w` | Non-blocking `40 ms` debounce (Orb, Limit Switch, Reset) |
| **4** | `comm_task` | `20 ms` | `2.00 ms` | `5.05 ms` | **74.8%** | `1024 w` | Dual USB-CDC + Wi-Fi TCP Contract A RX/TX handler |
| **3** | `supervisor_task` | `20 ms` | `2.00 ms` | `7.05 ms` | **64.8%** | `768 w` | Pure-C 8-state machine, wall guard & LIFO undo stack |
| **2** | `feedback_task` | `50 ms` | `0.50 ms` | `7.55 ms` | **84.9%** | `384 w` | Sole actuator owner (RGB LED, Buzzer, Relay, SG90 Servo) |
| **1** | `display_task` | `500 ms` | `44.0 ms` | `79.05 ms` | **84.2%** | `512 w` | Dirty-cached `16x2` I2C LCD under `xI2cMutex` |

---

## 📡 Closed-Loop Protocol Handshake (Contract A & B)

```mermaid
sequenceDiagram
    autonumber
    participant PS4 as 🎮 PS4 / Web UI
    participant BRG as 🖥️ Flask Bridge
    participant CV as 👁️ OpenCV ArUco
    participant PICO as 🧠 Pico 2 W (RTOS)

    PS4->>BRG: Enter PIN "4915" + Press ✕ (Orb ON)
    BRG->>PICO: KEY 4915 + ORB 1
    PICO-->>BRG: OK KEY -> AUTH 1 -> POS 2 1 3 -> STATE READY

    PS4->>BRG: Analog Stick Up (Forward) / L1 (Slight L)
    BRG->>PICO: MOVE U (or NUDGE L)
    PICO-->>BRG: STATE MOVING_STEP -> POS 2 0 3 -> STEP_DONE
    BRG->>CV: get_latest_state() (Homography + ArUco ID 0)
    CV-->>BRG: row=2, col=0, heading=270 deg (West)
    BRG->>PICO: CELL 2 0 3
    PICO-->>BRG: STATUS SYNCED -> STATE READY

    Note over PICO: Car hits Limit Switch in END (0,0) + Camera confirms (0,0)
    PICO-->>BRG: STATE REWARD_SEQUENCE (RGB Blue, Magnet OFF, Servo 90 deg 2s, 1 Step Back)
    PICO-->>BRG: POS 1 0 0 -> WIN -> STATE WON

    PS4->>BRG: Click AUTO-RETURN TO START
    BRG->>PICO: AUTO_RESET
    PICO-->>BRG: Replays LIFO Inverse Stack -> POS 2 1 3 -> STATE KEYPAD_LOCKED
```

---

## 🔌 Hardware Pinout Matrix (Raspberry Pi Pico 2 W)

| Subsystem | Component | Pico 2 W GPIO | Signal & Calibration |
| :--- | :--- | :--- | :--- |
| **Drivetrain** | L298N Left Motor | `GP4` (`IN1`), `GP3` (`IN2`), `GP10` (`ENA`) | `2.5 kHz` Dir PWM + `20 kHz` EN (`Default Trim: 195/255`) |
| **Drivetrain** | L298N Right Motor | `GP2` (`IN3`), `GP5` (`IN4`), `GP11` (`ENB`) | `2.5 kHz` Dir PWM + `20 kHz` EN (`Default Trim: 215/255`) |
| **Reward Drop** | 5V Relay → 12V Solenoid | `GP21` | Active-HIGH (`HIGH` = Hold Plate · `LOW` = Drop on Win) |
| **Reward Box** | SG90 Micro Servo | `GP17` | `50 Hz` PWM (`500 µs` Closed `0°` → `1450 µs` ACW `90°` for `2 s`) |
| **Sensors** | Winning Limit Switch | `GP16` | Active-LOW (`COM → GND`, pull-up, `40 ms` debounced) |
| **Sensors** | Capacitive Touch Orb | `GP15` | Active-HIGH (`40 ms` debounced driver + Web/PS4 `✕` toggle) |
| **Sensors** | Hardware Reset Button | `GP28` | Active-LOW (`40 ms` debounced, `<10 ms` emergency stop) |
| **Feedback** | Common-Cathode RGB LED | `GP7` (R), `GP8` (G), `GP9` (B) | **Green** = Armed · **Red** = Auth Lost · **Blue** = Won |
| **Feedback** | Passive Piezo Buzzer | `GP6` | `2 kHz` PWM (`3000 ms` non-blocking timer warning) |
| **Telemetry** | `16x2` I2C LCD | `GP0` (`SDA`), `GP1` (`SCL`) | `I2C0 @ 100 kHz` (`0x27`/`0x3F`, `2 ms` timeout, cached) |

---

## 🚀 Quick Start & Execution Modes

| Mode | PowerShell Command (from `MS_03\MS_03_Team_49_Code`) |
| :--- | :--- |
| **🔌 USB + Camera** *(Auto-COM)* | `$p=(python -c "from serial.tools import list_ports;a=[x.device for x in list_ports.comports() if x.vid==0x2E8A or 'Bluetooth' not in x.description];print(a[0] if a else 'COM5')").Trim(); python laptop_web/app.py --port $p --camera 0` |
| **🔌 USB (No Camera)** *(Auto-COM)* | `$p=(python -c "from serial.tools import list_ports;a=[x.device for x in list_ports.comports() if x.vid==0x2E8A or 'Bluetooth' not in x.description];print(a[0] if a else 'COM5')").Trim(); python laptop_web/app.py --port $p --no-vision` |
| **📶 Wi-Fi TCP (`:4242`)** | `python laptop_web/app.py --host 172.20.10.2 --camera 0` |
| **🧪 Mock + PS4 Simulator** | `python laptop_web/app.py --mock` |

> Open **`http://127.0.0.1:5000`** → Unlock with **`4915`** → Click **`🎮 controller: on`** to drive with your **PS4 DualShock 4** (or use Arrow keys + `Q`/`E`).

<details>
<summary><b>🛠️ Build Firmware (.uf2) &amp; Run All 262 Automated Tests</b></summary>

```powershell
# Compile MS_03/build/ms_03_team_49.uf2 (Pico SDK + ARM GCC 14.2 + Ninja)
powershell -ExecutionPolicy Bypass -File MS_03\build.ps1

# Run Protocol (133), FreeRTOS Integration (42), RTOS Task (43) & Flask Mock (44) Suites
powershell -ExecutionPolicy Bypass -File MS_03\MS_03_Team_49_Code\comms\run_test.ps1
powershell -ExecutionPolicy Bypass -File MS_03\MS_03_Team_49_Code\tasks\test_host\run_test_integration.ps1
powershell -ExecutionPolicy Bypass -File MS_03\MS_03_Team_49_Code\tasks\test_host\run_test_m5.ps1
python MS_03\MS_03_Team_49_Code\laptop_web\test_mock_flow.py
```

</details>

<details>
<summary><b>📂 Milestone 3 Folder &amp; Codebase Map</b></summary>

```text
MS_03/
├── 🎥 MS_03_Team_49_Video.mp4          # Full narrated hardware & PS4 controller demo video
├── 🎞️ media/
│   ├── ps4_live_run.gif                # Live PS4 maze navigation snippet
│   └── ps4_precision_control.gif       # Live DualShock 4 precision turns & micro-trims snippet
├── 📊 MS_03_Team_49_Diagram.slx        # Validated MATLAB Simulink / Stateflow RTOS chart
├── 🖼️ Poster — Logic Grid Car (Team 49).png
├── 🏎️ ms03_3D_printed _carbody.stl     # Custom 3D-printed Defender 90 shell
├── ⚙️ build.ps1 / build/ms_03_team_49.uf2
└── 💻 MS_03_Team_49_Code/
    ├── app/            # config.h, sm_types.h (Contract C), state_machine.c, main.c
    ├── tasks/          # 6 FreeRTOS tasks, rtos_objects.c, RM_ANALYSIS.md, PC FreeRTOS tests
    ├── drivers/        # 9 RTOS-safe layered HAL drivers (motors, servo, relay, LCD, sensors)
    ├── comms/          # protocol.c/.h (Contract A), wifi_tcp.c, 133-check unit suite
    ├── laptop_vision/  # calibrate.py (4-corner homography), vision_tracker.py (Contract B)
    └── laptop_web/     # Flask app.py, serial_bridge.py, SV OCTA UI, WebAudio SFX & PS4 Gamepad
```

</details>

---

<div align="center">

### 👥 Built by Team 49 — GUC CSEN 701

**Zeyad Elsawi · Ziad Tarek · Mark Takla · Youssef Mokhtar · Mohamed Ashraf · Hady Sameh · Jonathan Daksis**

<sub>Supervised by Dr. Catherine Elias · Eng. Bassant Elnaggar · Eng. Yaseen Abdulmajeed · Eng. Farah Khaled · Eng. Omar Riad</sub>

</div>
