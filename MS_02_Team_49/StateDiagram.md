# Logic Grid Car: State Diagram Explained

This file explains every part of our MATLAB Stateflow model, `MS_02_Team_49_Diagram.slx`: every region, state, arrow, input, output and message.

The model is built by the script `build_MS_02_Team_49_Diagram.m`. If you change the script, update this file too.

---

## 1. What the model is

The model is **one Stateflow chart** called `LogicGridCar`. It describes how the whole Logic Grid Car game behaves:

- unlocking the maze with the 4-digit code;
- checking that the player's hand is on the orb;
- moving the car one step at a time;
- checking the car's position with the camera;
- releasing the reward at the end;
- resetting the game.

The chart is split into **5 regions that run at the same time**, one per subsystem:

| # | Region | Subsystem in the project description | What it controls |
|---|--------|--------------------------------------|------------------|
| 1 | **GameFlow** | 1 Code validation, 3 Command execution, 5 Endgame | The game phases and the web-page screen |
| 2 | **OrbAuth** | 2 Bio-authentication gating | RGB LED and buzzer |
| 3 | **CarDrive** | 3 Command execution (physical car) | The two DC motors (H-bridge) |
| 4 | **Vision** | 4 Vision position verification (AI) | The SYNCED / DESYNC / NOT VISIBLE status |
| 5 | **Reward** | 5 Reward release | Electromagnet and servo |

Layout on screen: GameFlow is top-left, CarDrive bottom-left, OrbAuth top-right, Vision middle-right and Reward bottom-right. A legend box sits underneath.

---

## 2. How to build and open it

1. Open `build_MS_02_Team_49_Diagram.m` in MATLAB or MATLAB Online.
2. Run it. You can press **Run** or type `build_MS_02_Team_49_Diagram` in the Command Window.
3. The script:
   - builds the chart;
   - compiles it once to check Stateflow accepts it, printing `Chart compiled without errors.`;
   - saves `MS_02_Team_49_Diagram.slx` next to the script;
   - opens the chart.

If it ever prints `Rebuilding with explicit message data ...`, it has rebuilt the chart with every `send(NAME);` written as `NAME.data = 1; send(NAME);`. That is only a type detail for Stateflow and changes nothing about how the diagram behaves.

**What else is in the `.slx`:** besides the chart there are only small input ports (In blocks) for the 9 inputs and output ports (Out blocks) for the 7 outputs. They are there only so the chart has something connected and compiles without warnings. You can press Run, but with no input data every input is 0, so every region simply stays in its starting state. That is expected.

---

## 3. How to read the diagram (the notation of Tutorial 5)

We drew the chart the way Tutorial 5 (UML and FSM) draws state machines.

### 3.1 The pieces

| What you see | What it means |
|---|---|
| **Rounded box with a name**, e.g. `z2_Ready` | A **state**: one situation the machine can be in. The number in the name (`z2`) is the state number, like z0, z1, z2 in the tutorial. Each region uses its own letter: `z` GameFlow, `o` OrbAuth, `c` CarDrive, `v` Vision, `w` Reward. |
| **`en: ...` inside a state** | The **entry action**, run once when the state is entered. This is where the state's **outputs** are written, e.g. `en: ui = 2;`. |
| **Arrow between states** | A **transition**: the machine moves along it when its label becomes true. |
| **`[ ... ]` on an arrow** | A **guard** (condition). The arrow is taken when the condition is true. |
| **`~`, `&`, `\|`** | NOT, AND, OR. The tutorial writes NOT as `!`; Stateflow's MATLAB language uses `~`. So `[a & ~h]` means "arrow pressed AND hand NOT on orb". |
| **Arrow from a state back to itself** | A **self-loop**, meaning "stay here". Its guard is everything the other arrows don't cover, exactly like the tutorial's self-loops. |
| **Small arrow starting from nowhere** | The **initial (default) transition**: the state where the region or superstate starts (z0 in the tutorial). |
| **Big box with smaller states inside**, e.g. `Maze` | A **superstate** (hierarchy). An arrow leaving its border applies to every state inside it. An arrow pointing at its border enters it through its own initial arrow. |
| **Dashed region borders, numbered 1 to 5** | **Parallel (AND) regions**. All 5 are active at the same time. The number is the order they run in each time step. |
| **`after(3, sec)` on an arrow** | A **timer**: the arrow is taken 3 seconds after the state was entered. |
| **`send(STEP);`** | Sends a **message** to another region (broadcasting, see section 7). |
| **An arrow labelled just `STEP`** | Taken when the message `STEP` arrives. |
| **Small number at the start of an arrow** | Stateflow's **priority** when several arrows leave the same state: 1 is checked first. |

### 3.2 Moore machine: why outputs are inside the states

Tutorial 5 shows two kinds of machine:

- **Mealy:** the output is written on the arrow (`input / output`), so it depends on the state AND the input: `y(k) = g(z(k), u(k))`.
- **Moore:** the output is written inside the state, so it depends only on the state: `y(k) = g(z(k))`.

**Every region in our chart is a Moore machine.** Each state's outputs are in its `en:` line. For example, `o2_HandOn` always means a green LED and no buzzer, and `z3_AuthFailed` always means the AUTH FAILED screen.

Moore outputs stay constant for as long as the machine is in a state, which suits LEDs, motors and screens. In Mealy terms we'd write the same thing on every arrow into the state.

The **one** exception is CarDrive's timer arrow, `after(0.8, sec){send(STEP_DONE);}`, which sends a message on the arrow. Section 6.3 explains why.

### 3.3 The two checks from Tutorial 5

Every state that decides on inputs passes the tutorial's two checks:

- **Well-defined:** for every combination of input values there is an arrow (a self-loop counts), so the state always knows what to do.
- **Deterministic:** the guards leaving a state never overlap, so two arrows are never true at once.

Section 6 has a small table for each such state proving this.

States that only wait for a **timer** or a **message** (for example `z4_Moving` or `o1_Warning`) have no self-loop drawn. They simply stay until the timer or message arrives. A self-loop on them would leave and re-enter the state every 10 ms, which would restart the timer and re-send their messages.

---

## 4. Inputs (U): what the chart reads

All inputs are **binary** (true or false), like `u` and `r` in the tutorial's EX1.A and EX1.B.

| Input | Means "true" when … | Comes from |
|---|---|---|
| `s` | START was pressed on the web keypad | Web page served by the Pico W |
| `c` | The typed code is correct (4915) | Web page (it compares the 4 digits) |
| `h` | A hand is on the capacitive orb | Touch sensor (`cap_touch_sensor` driver) |
| `a` | An arrow (UP/DOWN/LEFT/RIGHT) was pressed | Web page |
| `l` | The limit switch at the END cell is pressed | Limit switch (`limit_switch` driver) |
| `v` | The ArUco marker on the car is visible to the camera | Camera PC (Python + OpenCV) over Wi-Fi |
| `m` | The camera's cell equals the virtual car's cell | Camera PC |
| `e` | The camera sees the car in the END cell | Camera PC |
| `r` | The reset button is pressed | Reset push button (`button_driver`) |

`s` and `a` mean "pressed in this sample". As in EX1.A, one press counts once, so holding a button doesn't count as many presses.

The **direction** of an arrow press (UP/DOWN/LEFT/RIGHT) isn't a state-machine input. The diagram only needs to know that *an* arrow was pressed. The motor driver uses the direction to decide which way the wheels turn.

---

## 5. Outputs (Y): what the chart sets

| Output | Values | Goes to |
|---|---|---|
| `ui` | Which web screen or message is shown. It always equals the number of the GameFlow state: 0 keypad and START; 1 "CODE INVALID: ACCESS DENIED."; 2 maze with arrows, ready; 3 "AUTHENTICATION FAILED: PLACE HAND ON ORB TO ACTIVATE."; 4 car moving (arrows locked); 5 waiting for the camera check; 6 "DESYNC DETECTED" pause (icon snaps to the camera cell); 7 "You have successfully completed the maze!" | Web page (and LCD) |
| `sync` | 0 nothing to show; 1 "SYNCED"; 2 "DESYNC DETECTED"; 3 "car NOT VISIBLE" | Web page |
| `rgb` | 1 red, 2 green, 3 blue (0 = off, only before the first step of the chart) | RGB LED (`rgb_led_driver`) |
| `buzzer` | 1 on, 0 off | Buzzer (`buzzer_driver`) |
| `motor` | 1 drive one step (in the pressed direction), −1 reverse one step, 0 stop | H-bridge + 2 DC motors (`motor_driver`) |
| `magnet` | 1 electromagnet ON (holding the reward plate), 0 OFF (plate drops) | Relay + electromagnet (`electromagnet_driver`) |
| `servo` | Servo angle in degrees: 0 closed, 90 open | Reward servo (`servo_driver`) |

---

## 6. The five regions, state by state and arrow by arrow

### 6.1 Region 1: GameFlow (runs 1st)

**Job:** the main game: keypad, unlock, step-by-step driving gated by the orb, waiting for the camera, winning, and reset.

**Structure (hierarchy):**
```
GameFlow
├── z0_Keypad                       (outside Session)
└── Session                         (superstate: everything after the first START)
    ├── z1_Denied
    ├── Maze                        (superstate: the game is unlocked)
    │   ├── z2_Ready
    │   ├── z3_AuthFailed
    │   ├── z4_Moving
    │   ├── z5_Verifying
    │   └── z6_DesyncPause
    └── z7_Win
```

**States:**

| State | Output (inside) | Meaning |
|---|---|---|
| `z0_Keypad` | `ui = 0` | Start screen: only the 4-digit keypad and START. **Initial state of GameFlow.** |
| `z1_Denied` | `ui = 1` | A wrong code was entered; "CODE INVALID: ACCESS DENIED." is shown. The player can type again. |
| `z2_Ready` | `ui = 2` | Maze, car icon and arrows are shown; waiting for an arrow press. **Initial state of Maze.** |
| `z3_AuthFailed` | `ui = 3` | An arrow was pressed without a hand on the orb. The press is ignored and the message is shown. |
| `z4_Moving` | `ui = 4`, `send(STEP);` | One step is being driven. Tells CarDrive to move. Other presses are ignored here, because the state has no arrow for `a`. |
| `z5_Verifying` | `ui = 5`, `send(CHECK);` | The step is done; asks Vision to check the car's position and waits for the answer. **If the car is not visible, the game stays here (paused)** until it is visible again. |
| `z6_DesyncPause` | `ui = 6` | The camera found the car in a different cell. "DESYNC DETECTED" is shown, controls pause for 1 s and the icon snaps to the camera's cell. |
| `z7_Win` | `ui = 7`, `send(WIN_CAR); send(WIN_ORB); send(WIN_REWARD);` | Win screen. Tells CarDrive, OrbAuth and Reward that the game is won. |

**Arrows:**

| From → To | Label | Meaning |
|---|---|---|
| (start) → `z0_Keypad` | initial arrow | GameFlow starts at the keypad. |
| `z0_Keypad` → `Maze` | `[~r & s & c]` | START pressed with the correct code (and no reset) unlocks the maze. Enters at `z2_Ready` through Maze's initial arrow. |
| `z0_Keypad` → `z1_Denied` | `[~r & s & ~c]` | START pressed with a wrong code. |
| `z0_Keypad` → itself | `[r \| ~s]` | Stay: either reset is held or START wasn't pressed. |
| `Session` border → `z0_Keypad` | `[r]` | **Reset at any time.** One arrow on the Session border covers `z1`, every Maze state and `z7`. |
| `z1_Denied` → `Maze` | `[s & c]` | Correct code entered on a retry: unlock. |
| `z1_Denied` → itself | `[~(s & c)]` | Stay: no START, or the code is still wrong. |
| `Maze` border → `z7_Win` | `[l & e]` | **Win:** the limit switch is pressed AND the camera confirms the END cell (the project needs both). Works from any Maze state. |
| `z2_Ready` → `z4_Moving` | `[a & h]` | Arrow pressed with a hand on the orb: do one step. |
| `z2_Ready` → `z3_AuthFailed` | `[a & ~h]` | Arrow pressed without a hand: refuse. |
| `z2_Ready` → itself | `[~a]` | Stay: no arrow pressed. |
| `z3_AuthFailed` → `z2_Ready` | `[h]` | Hand placed on the orb: ready again. |
| `z3_AuthFailed` → itself | `[~h]` | Stay: still no hand. |
| `z4_Moving` → `z5_Verifying` | `STEP_DONE` (message) | CarDrive reports the step is finished. |
| `z5_Verifying` → `z2_Ready` | `SYNCED` (message) | Camera agrees with the virtual position: continue. |
| `z5_Verifying` → `z6_DesyncPause` | `DESYNC` (message) | Camera disagrees: pause. |
| `z6_DesyncPause` → `z2_Ready` | `after(1, sec)` | Controls come back after 1 second. |
| (Session start) → `z1_Denied` | initial arrow | Formal starting state of Session. In practice Session is always entered directly at `z1` or `Maze` by the arrows from `z0`. |
| (Maze start) → `z2_Ready` | initial arrow | Used every time an arrow points at the Maze border. |

**Why `z1`, the Maze states and `z7` have no `~r &` in their guards:** in Stateflow, arrows on an outer border are always checked **before** arrows inside. When `r` is true, `Session`'s `[r]` arrow fires first, so the inner guards never need to repeat "and not reset". In Tutorial 5's EX1.B every guard starts with `!r`; hierarchy saves us from writing that everywhere. `z0_Keypad` is outside Session, so it carries `~r` itself, exactly like EX1.B.

**Well-defined and deterministic checks:**

`z0_Keypad` (inputs r, s, c):

| r | s | c | Arrow taken |
|---|---|---|---|
| 1 | any | any | stay (`[r \| ~s]`) |
| 0 | 0 | any | stay (`[r \| ~s]`) |
| 0 | 1 | 1 | → Maze (`[~r & s & c]`) |
| 0 | 1 | 0 | → z1_Denied (`[~r & s & ~c]`) |

Every row has exactly one arrow.

`z1_Denied` (r is handled by the Session border): `s & c` → Maze; anything else → stay.

`z2_Ready` (inputs a, h):

| a | h | Arrow taken |
|---|---|---|
| 0 | any | stay (`[~a]`) |
| 1 | 1 | → z4_Moving |
| 1 | 0 | → z3_AuthFailed |

`z3_AuthFailed`: `h` → z2_Ready; `~h` → stay.

`z4_Moving`, `z5_Verifying`, `z6_DesyncPause` and `z7_Win` wait for a message or timer (section 3.3).

---

### 6.2 Region 2: OrbAuth (runs 2nd)

**Job:** watch the capacitive orb all the time and show the result on the RGB LED and buzzer.

```
OrbAuth
├── NoHand            (superstate: no hand on the orb)
│   ├── o0_Silent
│   └── o1_Warning
├── o2_HandOn
└── o3_Won
```

**States:**

| State | Output (inside) | Meaning |
|---|---|---|
| `o0_Silent` | `rgb = 1` (red), `buzzer = 0` | No hand, no beeping. **Where OrbAuth starts** (red, silent at power-up). |
| `o1_Warning` | `rgb = 1` (red), `buzzer = 1` | The hand was just removed: red LED and a 3-second warning beep. |
| `o2_HandOn` | `rgb = 2` (green), `buzzer = 0` | A hand is on the orb: authenticated, movement allowed. |
| `o3_Won` | `rgb = 3` (blue), `buzzer = 0` | The game is won: blue LED. |

**Arrows:**

| From → To | Label | Meaning |
|---|---|---|
| (start) → `NoHand` → `o0_Silent` | initial arrows | At power-up there's no hand: red, silent. |
| `NoHand` border → `o2_HandOn` | `[h]` | A hand is placed, from Silent or from Warning. This also stops the beep. |
| `NoHand` border → `o3_Won` | `WIN_ORB` (message) | Game won while no hand is on the orb. |
| `o0_Silent` → itself | `[~h]` | Stay: still no hand. |
| `o1_Warning` → `o0_Silent` | `after(3, sec)` | The warning beep lasts 3 seconds. |
| `o2_HandOn` → `o3_Won` | `WIN_ORB` (message) | Game won while the hand is on the orb. |
| `o2_HandOn` → `o1_Warning` | `[~h]` | Hand removed: red plus a 3 s beep. This arrow goes straight to `o1`, not to NoHand's start state, because losing the hand must beep. |
| `o2_HandOn` → itself | `[h]` | Stay: hand still there. |
| `o3_Won` → `o0_Silent` | `[r]` | Reset: back to red and silent. If the hand is still on the orb, the next step goes on to green. |
| `o3_Won` → itself | `[~r]` | Stay blue until reset. |

**Priority detail:** in `o2_HandOn` the `WIN_ORB` arrow is number 1, so winning always beats "hand removed" if both happen in the same step. The same applies on the NoHand border: `WIN_ORB` is checked before `[h]`.

**Checks:** `o0_Silent`: `h` → HandOn (border arrow), `~h` → stay. `o2_HandOn`: `h` → stay, `~h` → Warning. `o3_Won`: `r` → Silent, `~r` → stay. Each is complete with no overlap. `o1_Warning` waits for its timer; a hand placed during the beep still leaves at once through the NoHand border `[h]`.

**OrbAuth doesn't react to reset, except in `o3_Won`.** That's on purpose: the orb always shows the real hand status.

---

### 6.3 Region 3: CarDrive (runs 3rd)

**Job:** drive the two DC motors through the H-bridge, either one step on request or the final step back after winning.

```
CarDrive
├── c0_Stopped
├── c1_Driving
└── Endgame           (superstate: after the win)
    ├── c2_Halt
    ├── c3_StepBack
    └── c4_Parked
```

**States:**

| State | Output | Meaning |
|---|---|---|
| `c0_Stopped` | `motor = 0` | Motors off, waiting. **Initial state.** |
| `c1_Driving` | `motor = 1` | Driving one maze step in the pressed direction. |
| `c2_Halt` | `motor = 0` | Win: stop all motors and wait while the plate drops. **Initial state of Endgame.** |
| `c3_StepBack` | `motor = -1` | Drive one step backwards to reveal the dropped plate. |
| `c4_Parked` | `motor = 0` | Finished; stays stopped until reset. |

**Arrows:**

| From → To | Label | Meaning |
|---|---|---|
| (start) → `c0_Stopped` | initial arrow | Motors start off. |
| `c0_Stopped` → `c1_Driving` | `STEP` (message) | GameFlow asked for one step. |
| `c0_Stopped` → `Endgame` | `WIN_CAR` (message) | Game won: enter Endgame (starts at `c2_Halt`). |
| `c1_Driving` → `c0_Stopped` | `after(0.8, sec){send(STEP_DONE);}` | After 0.8 s (the time of one step) the step is finished: stop and tell GameFlow `STEP_DONE`. |
| `c1_Driving` → `c0_Stopped` | `[r]` | Reset during a step: stop and **don't** send `STEP_DONE`. |
| `c1_Driving` → `Endgame` | `WIN_CAR` (message) | Won while still driving: stop and go to Endgame. |
| `Endgame` border → `c0_Stopped` | `[r]` | Reset after the win: back to normal. |
| `c2_Halt` → `c3_StepBack` | `after(2, sec)` | Wait 2 s, the time the electromagnet and servo need to release the reward. |
| `c3_StepBack` → `c4_Parked` | `after(0.8, sec)` | One step back takes 0.8 s, then stop. |
| (Endgame start) → `c2_Halt` | initial arrow | Used when `WIN_CAR` points at the Endgame border. |

**Why `STEP_DONE` is sent on an arrow and not inside a state (the one exception to "outputs inside states"):** the only place where "a step finished" really happens is the end of `c1_Driving`'s timer. Putting `send(STEP_DONE)` in `c0_Stopped`'s entry would also send it at power-up and after every reset, which is wrong.

**Why `c1_Driving` has its own `[r]` arrow (checked first):** messages wait in a queue until someone takes them. If reset were pressed mid-step and the car still sent `STEP_DONE`, that message would wait until the next game and wrongly complete that game's first step at once. Cancelling the step on reset prevents this.

**Priorities:** in `c0_Stopped`, `WIN_CAR` is checked before `STEP`. In `c1_Driving`, the order is `[r]`, then `WIN_CAR`, then the timer.

**0.8 s and 2 s are our estimates.** Tune them on the real car.

---

### 6.4 Region 4: Vision (runs 4th)

**Job:** after every step, compare the camera's view (the ArUco marker on the car) with the virtual car on the web page.

```
Vision
├── v0_Waiting
└── Active            (superstate: a check has happened in this game)
    ├── v1_Evaluating
    ├── v2_Synced
    ├── v3_Desync
    └── v4_Hidden
```

**States:**

| State | Output | Meaning |
|---|---|---|
| `v0_Waiting` | `sync = 0` | Nothing checked yet. **Initial state.** |
| `v1_Evaluating` | `sync = 0` | Reading the camera inputs `v` and `m` once. |
| `v2_Synced` | `sync = 1`, `send(SYNCED);` | Camera cell = virtual cell. Shows "SYNCED" and tells GameFlow. |
| `v3_Desync` | `sync = 2`, `send(DESYNC);` | Different cells (wheel slip, wrong turn, wall). Shows "DESYNC DETECTED" and tells GameFlow. |
| `v4_Hidden` | `sync = 3` | Marker not visible. Shows "car NOT VISIBLE". GameFlow keeps waiting in `z5_Verifying`, so movement is paused. |

**Arrows:**

| From → To | Label | Meaning |
|---|---|---|
| (start) → `v0_Waiting` | initial arrow | Starts with nothing to show. |
| `v0_Waiting` → `v1_Evaluating` | `CHECK` (message) | GameFlow asks for a check after a step. |
| `v1_Evaluating` → `v2_Synced` | `[v & m]` | Visible and in the right cell. |
| `v1_Evaluating` → `v3_Desync` | `[v & ~m]` | Visible but in the wrong cell. |
| `v1_Evaluating` → `v4_Hidden` | `[~v]` | Marker not visible. |
| `v2_Synced` → `v1_Evaluating` | `CHECK` (message) | The next step asks for a new check. |
| `v3_Desync` → `v1_Evaluating` | `CHECK` (message) | Same, after a desync. |
| `v4_Hidden` → `v1_Evaluating` | `[v]` | Marker visible again: evaluate again (this sends SYNCED or DESYNC). |
| `v4_Hidden` → itself | `[~v]` | Stay: still not visible. |
| `Active` border → `v0_Waiting` | `[r]` | Reset: clear the status. |
| (Active start) → `v1_Evaluating` | initial arrow | Formal starting state of Active (Active is always entered through the `CHECK` arrow into `v1`). |

**Checks:** `v1_Evaluating` (inputs v, m):

| v | m | Arrow taken |
|---|---|---|
| 1 | 1 | → v2_Synced |
| 1 | 0 | → v3_Desync |
| 0 | any | → v4_Hidden |

`v4_Hidden`: `v` → Evaluating, `~v` → stay. Both are complete with no overlap.

`v2_Synced` and `v3_Desync` keep their status on screen until the next `CHECK`. That's why they're separate states and not a quick return to `v0` (in a Moore machine the output belongs to the state).

---

### 6.5 Region 5: Reward (runs 5th)

**Job:** hold the reward and release it when the game is won.

```
Reward
├── w0_Armed
└── Releasing         (superstate: the reward is being or has been released)
    ├── w1_Drop
    └── w2_Done
```

**States:**

| State | Output | Meaning |
|---|---|---|
| `w0_Armed` | `magnet = 1`, `servo = 0` | Electromagnet ON (holding the metal plate), servo closed. **Initial state.** |
| `w1_Drop` | `magnet = 0`, `servo = 90` | Win: electromagnet OFF, so the plate drops; servo opens to 90°. **Initial state of Releasing.** |
| `w2_Done` | `magnet = 0`, `servo = 0` | After 2 s the servo goes back to 0°; the magnet stays off. |

**Arrows:**

| From → To | Label | Meaning |
|---|---|---|
| (start) → `w0_Armed` | initial arrow | The reward is held at power-up. |
| `w0_Armed` → `Releasing` | `WIN_REWARD` (message) | Game won: release (starts at `w1_Drop`). |
| `w1_Drop` → `w2_Done` | `after(2, sec)` | The servo stays at 90° for 2 seconds, as the project description says. |
| `Releasing` border → `w0_Armed` | `[r]` | Reset: re-energise the electromagnet and close the servo. |
| (Releasing start) → `w1_Drop` | initial arrow | Used when `WIN_REWARD` points at the Releasing border. |

The project description mentions both a reward mechanism with the electromagnet (Phase 4) and the servo ("Reward Logic"). Our kit has both, so the model drives both.

---

## 7. Messages (how the regions talk to each other)

| Message | Sent by (where) | Received by (arrow) | Meaning |
|---|---|---|---|
| `STEP` | GameFlow, entering `z4_Moving` | CarDrive `c0_Stopped → c1_Driving` | "Drive one step now." |
| `STEP_DONE` | CarDrive, arrow `c1_Driving → c0_Stopped` (after 0.8 s) | GameFlow `z4_Moving → z5_Verifying` | "The step is finished." |
| `CHECK` | GameFlow, entering `z5_Verifying` | Vision `v0`/`v2`/`v3 → v1_Evaluating` | "Check the car's position." |
| `SYNCED` | Vision, entering `v2_Synced` | GameFlow `z5_Verifying → z2_Ready` | "Position is correct." |
| `DESYNC` | Vision, entering `v3_Desync` | GameFlow `z5_Verifying → z6_DesyncPause` | "Position is wrong." |
| `WIN_CAR` | GameFlow, entering `z7_Win` | CarDrive `c0`/`c1 → Endgame` | "Game won: stop and step back." |
| `WIN_ORB` | GameFlow, entering `z7_Win` | OrbAuth `NoHand`/`o2 → o3_Won` | "Game won: LED blue." |
| `WIN_REWARD` | GameFlow, entering `z7_Win` | Reward `w0_Armed → Releasing` | "Game won: release the reward." |

**How a message works:** `send(NAME)` puts the message in a waiting line (a queue). The receiving region picks it up the next time it runs; with our ordering that's within one 10 ms step. Each message is **used by exactly one receiver**. That's why winning sends three separate messages (`WIN_CAR`, `WIN_ORB`, `WIN_REWARD`) instead of one message for three regions.

**Why messages and not Stateflow events:** we first used events, `send(EVENT, Region)`. Stateflow warns about those because the receiving region reacts immediately, in the middle of the sender's step (a "recursive" broadcast), and future MATLAB versions will remove that. Messages are queued, so nothing happens recursively and there are no warnings.

**Sends sit inside states that have no self-loop** (`z4`, `z5`, `z7`, `v2`, `v3`), so each message is sent exactly once per visit.

---

## 8. The four required concepts: where they are and why

### 8.1 Concurrency
All 5 regions are **active at the same time**. Every 10 ms (the chart's sample time of 0.01 s) Stateflow runs all of them, in the order of the numbers on the regions: 1 GameFlow, 2 OrbAuth, 3 CarDrive, 4 Vision, 5 Reward. While the car drives (CarDrive), the orb is still watched (OrbAuth) and the reward is still held (Reward), all simultaneously.

### 8.2 Orthogonality
The regions are **independent dimensions** of the system. The chart is split with an **AND decomposition**, shown by the dashed borders. At every moment the system is in exactly **one state of each region**, for example `z2_Ready` + `o2_HandOn` + `c0_Stopped` + `v2_Synced` + `w0_Armed`.

This avoids **state explosion**. One flat machine would need a state for every combination:
8 (GameFlow) × 4 (OrbAuth) × 5 (CarDrive) × 5 (Vision) × 3 (Reward) = **2400 states**.
With orthogonal regions we draw only **8 + 4 + 5 + 5 + 3 = 25**.

The regions influence each other only through messages and shared inputs, never by being inside one another.

### 8.3 Broadcasting
One region **triggers transitions in another** by sending a message (section 7). The chain for one step is:
`GameFlow --STEP--> CarDrive --STEP_DONE--> GameFlow --CHECK--> Vision --SYNCED/DESYNC--> GameFlow`.
Winning broadcasts to three regions: `WIN_CAR`, `WIN_ORB`, `WIN_REWARD`.

### 8.4 Hierarchy
Superstates group related states. An arrow on a superstate's border applies to everything inside it:

| Superstate | Contains | What its border arrow does |
|---|---|---|
| `Session` (GameFlow) | `z1`, `Maze`, `z7` | `[r]` → keypad: one reset arrow instead of one per state |
| `Maze` (GameFlow) | `z2`–`z6` | `[l & e]` → win, from whatever the car was doing |
| `NoHand` (OrbAuth) | `o0`, `o1` | `[h]` → green and `WIN_ORB` → blue, from both inner states |
| `Endgame` (CarDrive) | `c2`–`c4` | `[r]` → stopped |
| `Active` (Vision) | `v1`–`v4` | `[r]` → waiting |
| `Releasing` (Reward) | `w1`, `w2` | `[r]` → armed |

Compare with Tutorial 5's EX1.B, where a reset arrow is drawn from **every** state to z0 and every other guard starts with `!r`. Hierarchy says the same with one arrow per superstate.

---

## 9. A full game, step by step

Starting at power-up, every region is in its initial state:
GameFlow `z0_Keypad` (ui 0) · OrbAuth `o0_Silent` (red) · CarDrive `c0_Stopped` · Vision `v0_Waiting` · Reward `w0_Armed` (magnet on).

1. **Wrong code.** START pressed with a wrong code (`s` and not `c`): GameFlow goes to `z1_Denied`, ui 1, "CODE INVALID: ACCESS DENIED."
2. **Correct code.** START pressed with 4915 (`s & c`): GameFlow goes to Maze and starts in `z2_Ready`, ui 2. The maze and arrows appear.
3. **Arrow pressed without a hand.** `a & ~h`: `z3_AuthFailed`, ui 3, "AUTHENTICATION FAILED …". The car doesn't move.
4. **Hand placed on the orb.** `h` is true. OrbAuth: `o0_Silent` → `o2_HandOn`, green LED. GameFlow: `z3_AuthFailed` → `z2_Ready`.
5. **Arrow pressed with a hand.** `a & h`: GameFlow → `z4_Moving` (ui 4, arrows locked) and sends `STEP`. CarDrive: `c0` → `c1_Driving`, motor = 1.
6. **Step finishes.** After 0.8 s CarDrive returns to `c0_Stopped` (motor = 0) and sends `STEP_DONE`. GameFlow → `z5_Verifying` (ui 5) and sends `CHECK`. Vision → `v1_Evaluating`.
7. **Camera answers.**
   - Right cell (`v & m`): Vision `v2_Synced` (sync 1, "SYNCED") sends `SYNCED`, and GameFlow goes back to `z2_Ready`.
   - Wrong cell (`v & ~m`): Vision `v3_Desync` (sync 2, "DESYNC DETECTED") sends `DESYNC`. GameFlow goes to `z6_DesyncPause` (ui 6, icon snaps to the camera cell), then after 1 s back to `z2_Ready`.
   - Marker hidden (`~v`): Vision `v4_Hidden` (sync 3, "car NOT VISIBLE"). GameFlow **stays** in `z5_Verifying`, so movement is paused. When the marker is visible again, Vision re-evaluates and answers SYNCED or DESYNC.
8. **Hand removed at any time.** OrbAuth: `o2_HandOn` → `o1_Warning`, red LED and buzzer for 3 s, then `o0_Silent`. Any arrow pressed meanwhile gives AUTH FAILED (step 3).
9. **Reaching the END cell.** The limit switch is pressed AND the camera sees the END cell (`l & e`). GameFlow leaves Maze to `z7_Win` (ui 7, "You have successfully completed the maze!") and sends the three win messages:
   - OrbAuth → `o3_Won`, **blue LED**.
   - CarDrive → `Endgame`: `c2_Halt` (motors stop) for 2 s, then `c3_StepBack` (motor −1) for 0.8 s, then `c4_Parked`.
   - Reward → `Releasing`: `w1_Drop` (magnet off so the plate drops, servo 90°) for 2 s, then `w2_Done` (servo back to 0°).
10. **Reset button.** `r` is true:
    - GameFlow: the `Session` border arrow returns to `z0_Keypad` (keypad screen).
    - OrbAuth: from `o3_Won` back to `o0_Silent` (red), then green if the hand is on the orb.
    - CarDrive: from `Endgame` (or `c1_Driving`) back to `c0_Stopped`.
    - Vision: from `Active` back to `v0_Waiting` (status cleared).
    - Reward: from `Releasing` back to `w0_Armed` (electromagnet on again, servo closed).

---

## 10. Timing summary

| Timer | Where | Why |
|---|---|---|
| 10 ms | Whole chart (sample time 0.01 s) | Every region is checked 100 times per second |
| 0.8 s | `c1_Driving` → `c0_Stopped` | Duration of one maze step (estimate, tune on the car) |
| 1 s | `z6_DesyncPause` → `z2_Ready` | Project: controls re-enabled after 1 second |
| 3 s | `o1_Warning` → `o0_Silent` | Project: buzzer sounds for 3 seconds when the hand is removed |
| 2 s | `w1_Drop` → `w2_Done` | Project: servo at 90° for 2 seconds |
| 2 s | `c2_Halt` → `c3_StepBack` | Wait for the plate to drop before reversing |
| 0.8 s | `c3_StepBack` → `c4_Parked` | One step backwards |

---

## 11. Stateflow rules that make the diagram work

1. **Outer arrows first.** A superstate's border arrows are checked before the arrows of the states inside it. That's why one `[r]` on `Session` beats everything inside.
2. **Priority numbers.** When several arrows leave one state, the number on each arrow is the checking order, and the first true one is taken. Our guards never overlap, so the order only matters where a message and a condition could happen together (`WIN_ORB` before `[~h]`, `WIN_CAR` before `STEP`, `[r]` before `WIN_CAR` and the timer in `c1`).
3. **Entering a superstate** through its border always goes to its initial state (the arrow from nowhere inside it).
4. **A self-loop leaves and re-enters the state** each time it's taken, so the `en:` line runs again. That's harmless for states that only write outputs, because they write the same values again. It's also why timer and message states have no self-loop (section 3.3).
5. **Timers** (`after(T, sec)`) start counting when the state is entered.
6. **Messages** are queued and used once (section 7).

---

## 12. What the model does not include (simplifications)

- **Step direction:** the chart says "drive one step" (`motor = 1`). Which direction is passed straight to the motor driver from the pressed arrow.
- **Maze cells and walls:** the chart doesn't store the car's cell. The camera system computes `m` (cells match) and `e` (car in END cell) and the web page draws the icon. The chart decides only what to do with those answers.
- **Typing the 4 digits:** the web page checks the code and gives the chart `c`.
- **Returning the car to START on reset:** the chart stops the motors and resets every region. Moving the car physically back to the start cell isn't modelled as a motor sequence.
- **Times:** 0.8 s per step and the 2 s halt are estimates; the other times come from the project description.

---

## 13. Words used in this file

| Word | Meaning |
|---|---|
| State | One situation a machine can be in (a rounded box). |
| Superstate | A state that contains other states (hierarchy). |
| Region | One of the 5 parallel parts of the chart (dashed border). |
| Transition | An arrow between states. |
| Guard | The condition in `[ ]` on an arrow. |
| Self-loop | An arrow from a state to itself: "stay". |
| Initial (default) transition | The arrow from nowhere marking where a region or superstate starts. |
| Entry action (`en:`) | What a state does once when it's entered; here, its outputs. |
| Moore machine | Outputs depend only on the current state (written inside states). |
| Mealy machine | Outputs depend on state and input (written on arrows). Not used here. |
| Message | A signal one region sends to another with `send(NAME)`, queued and used once. |
| Sample time | How often the chart runs: every 0.01 s. |
| Well-defined | Every input combination has an arrow. |
| Deterministic | No two arrows from the same state are true at the same time. |
