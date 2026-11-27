# OpenCV Vision — Run & Test Instructions (Team 49)

> **Who this is for:** any teammate (or the TA) running the ArUco camera system on **any laptop**.
> **Owner:** Member 2 (AI Vision). Code lives in `MS_03/MS_03_Team_49_Code/laptop_vision/`.

---

## 0. TL;DR — which Python and how to test (read this first)

**Which Python?** Use **Anaconda Prompt** (Start menu) so `python` is the Anaconda one. It already has `opencv-contrib-python 4.11.0.86`, `numpy 1.26.4`, `Flask`, `pyserial`. The `python` that Git Bash / MSYS2 puts on PATH has no pip and **cannot** run OpenCV. From any other terminal use the full path:
`& C:\Users\markr\anaconda3\python.exe laptop_vision\calibrate.py --markers`.
Use the **same** interpreter for calibrate, tracker and web app (mixing them gives `ModuleNotFoundError`).
Another laptop: `pip install opencv-contrib-python==4.11.0.86 numpy==1.26.4 flask pyserial`.

**Test ladder** (run from `MS_03\MS_03_Team_49_Code`):

| # | Needs | Command | Pass looks like |
| :-- | :-- | :-- | :-- |
| 1 | nothing | `python laptop_vision\vision_tracker.py --selftest` | last line `ALL TESTS PASSED` (21 checks) |
| 2 | nothing | `python laptop_web\test_mock_flow.py` | `ALL PASSED` |
| 3a | webcam + printed markers | `python laptop_vision\calibrate.py --markers` | window sees all 4 corner markers, saves `calibration.json` after ~10 stable frames (fallback: `--click`) |
| 3b | same | `python laptop_vision\vision_tracker.py --debug` | orange grid lines up with the maze; the checks in the table below pass |
| 4 | webcam + Pico firmware | `python laptop_web\app.py --port COM5` | browser badge `vision: camera`; each step ends SYNCED / DESYNC DETECTED / car NOT VISIBLE |

**Test 3b checks** (press `q` to quit):

| Do this | Expect |
| :-- | :-- |
| Car in each of the 8 cells | text shows the matching `cell r<row> c<col>` |
| Cover the car marker with your hand | red `car NOT VISIBLE` within ~0.5 s |
| Uncover it | cell reappears within a few frames |
| Rotate the car 90° | `head` changes (0=N, 90=E, 180=S, 270=W) |
| Nudge the camera slightly | the orange grid re-snaps by itself |

No printer yet? You can try the PNGs from `laptop_vision\markers\` full-screen on a phone (glare can hurt detection — use paper for the demo). Wrong camera/no picture: `--camera 1`, then `--camera 2`.

**Status:** Tests 1–2 pass. Tests 3–4 need the physical setup / firmware (not yet verified on real hardware). **`calibration.json` is per camera + laptop + maze position — never commit or copy it; recalibrate on each setup.**

---

## 1. What the vision system does (background)

### 1.1 Why the camera is on the laptop, not the Pico (from MS_02)

- The **overhead USB webcam is NOT wired to the Pico's GPIO pins.** The RP2040/RP2350 has no RAM and no USB-host driver to run OpenCV.
- Instead: **webcam plugs into the laptop**, hanging above the physical maze. A Python script (`OpenCV` + `cv2.aruco`) finds the ArUco marker glued to the car roof, works out which maze cell `(row, col)` the car is in, and feeds that to the Flask web server, which compares it with the virtual car position.
- In **MS_02** this was only modelled in Stateflow (no C driver, no Python). The actual OpenCV code is an **MS_03** deliverable — that's what this document covers.

### 1.2 The three statuses the web UI shows (MS_02 spec, now implemented)

| Camera reading | Web UI shows | What happens |
| :--- | :--- | :--- |
| Camera cell **==** virtual cell | `SYNCED` | Normal operation |
| Camera cell **!=** virtual cell (wheel slip, wrong turn, collision) | `DESYNC DETECTED` | Controls pause, virtual icon snaps to camera cell, re-enabled after **1 second** |
| Marker occluded / lost | `car NOT VISIBLE` | Movement commands paused until the marker is seen again |

These map to the bridge handshake: after each step the firmware sends `STEP_DONE`, the laptop replies with `CELL r c` or `LOST`.

### 1.3 The two Python files (Contract B)

| File | Role |
| :--- | :--- |
| `laptop_vision/calibrate.py` | One-time setup: prints markers, computes the **homography** (camera pixels → maze grid), saves `calibration.json` |
| `laptop_vision/vision_tracker.py` | The tracker itself: `VisionTracker(camera_index, maze_rows, maze_cols, car_marker_id)` with `.start()`, `.stop()`, `.get_latest_state()` → `{visible, row, col, heading_deg, timestamp}` |

Grid truth is **`app/config.h`** (`MAZE_ROWS=2`, `MAZE_COLS=4`). `(row=0, col=0)` is the **top-left** cell of the warped maze; row grows downward, col grows rightward. Markers: `DICT_4X4_50` — **car = ID 0** (40 mm, its top edge = car forward), **corners = IDs 1–4** (30 mm, pasted at the four grid-corner centers; any ID may sit at any corner).

---

## 2. Physical setup (do this once per demo table)

### 2.1 Print the markers

```powershell
cd MS_03\MS_03_Team_49_Code
python laptop_vision\calibrate.py --gen-markers
```

This writes PNGs to `laptop_vision\markers\`:

- `marker_id0_car_40mm.png` — glue/cut this onto the **car roof**, black border flat, **printed at exactly 40 mm** wide (scale in the print dialog, don't "fit to page").
- `marker_id1_corner_30mm.png` … `marker_id4_corner_30mm.png` — one at each **grid corner center** of the physical maze, printed at **exactly 30 mm**.

Print settings: **100 % scale**, no "fit to page", matte paper (glossy paper reflects and confuses the camera). Measure with a ruler after printing — size must be right or cell detection shifts.

### 2.2 Place the camera and maze

1. Mount the USB webcam **overhead**, looking straight down at the whole maze, roughly parallel to the table. The whole maze + all 4 corner markers must be inside the picture, with a little margin.
2. Maze orientation for our default config: **START = bottom-left, END = top-right** as seen from above (matches `app/config.h`).
3. Corner markers at the **center of each grid corner** (where the 4 cell borders meet), flat, fully visible, not overlapping maze walls' shadows.
4. Plug the webcam into the laptop. Close other apps that use the camera (Teams/Zoom hold it hostage).

### 2.3 Safety / beginner notes

- USB webcam on the **laptop only** — never wire a camera to Pico GPIO.
- Nothing here touches 5 V/12 V circuits; still, don't lean cables across the motor battery supply while the car runs.
- If the car is powered while you lean over the maze, lift the car off the ground first (wheels spin on touch of an arrow key).

---

## 3. Install OpenCV (once per laptop)

**Important:** install **`opencv-contrib-python`**, NOT plain `opencv-python` — ArUco lives in the *contrib* package in OpenCV ≥ 4.7.

```powershell
pip install opencv-contrib-python pyserial flask
```

If you use Anaconda (recommended on this PC):

```powershell
C:\Users\markr\anaconda3\python.exe -m pip install opencv-contrib-python pyserial flask
```

Verify:

```powershell
python -c "import cv2; print(cv2.__version__); assert hasattr(cv2, 'aruco'); print('aruco OK')"
```

Expected here: `4.11.0` + `aruco OK`.

> **Known pitfall:** letting pip resolve dependencies freely can upgrade you to OpenCV 5.x + numpy 2.x, which breaks `scipy`/`numba` and sometimes `flask`. If that happens: `pip install opencv-contrib-python==4.11.0.86 numpy==1.26.4`.

---

## 4. Calibrate (once per camera + laptop + maze position)

Calibration produces `laptop_vision\calibration.json`. **Every different camera, laptop, or moved camera/maze needs its own calibration.** If you move the camera, redo it.

### Step A — generate markers (if not done)

```powershell
python laptop_vision\calibrate.py --gen-markers
```

### Step B — live calibration with corner markers (preferred)

```powershell
python laptop_vision\calibrate.py --markers
```

- The window shows the camera. Arrange the 4 corner markers so all four are visible.
- Hold still for **~10 stable frames** and it auto-captures. You can force a capture with **SPACE**, abort with **ESC**.
- Saves `calibration.json` (records which source was used, frame size, and the homography `H`).

### Step B′ — fallback: click the four corners (no markers needed)

```powershell
python laptop_vision\calibrate.py --click
```

Click **TL → TR → BR → BL** of the maze rectangle in the picture. **Right-click = undo last point**, **ENTER = save**. Use this if a marker is lost/damaged on demo day.

### Step B″ — calibrate from a saved photo

```powershell
python laptop_vision\calibrate.py --image path\to\photo.jpg
```

Useful when the camera is hard to reach: take a photo with your phone of the same view, then calibrate offline. (The photo's view must match what the USB camera sees.)

Useful flags: `--camera N` if the wrong camera opens (laptop built-in = 0, USB usually 0–2), `--out other_name.json` to keep multiple calibrations.

---

## 5. Standalone tests (no Pico, no Flask needed)

### 5.1 Synthetic self-test (works with **no camera at all**)

```powershell
python laptop_vision\vision_tracker.py --selftest
```

21 checks: every cell `(0,0)…(1,3)` acquired, debounce rejects stray frames, out-of-bounds marker rejected, marker lost → `visible=False` after 0.5 s then recovery, heading snaps to 0°/90°, and tracking still works from `calibration.json` alone (no corner markers in view), a dead camera drops to `visible=False`, and a `calibration.json` made for another grid size is rebuilt. **Must print `ALL TESTS PASSED`.**

### 5.2 Live debug window (real camera)

```powershell
python laptop_vision\vision_tracker.py --debug
# or: python laptop_vision\vision_tracker.py --camera 1 --debug
```

You should see: the camera picture, an **orange grid** warped onto the maze, green boxes around detected markers, and text like `cell r1 c2  head 90deg` or red `car NOT VISIBLE`.

**Test script (do this before every demo):**

1. Put the car in **every cell** → text shows the matching `r,c` (watch for a one-frame flicker; it's debounced).
2. Cover the marker with your hand → red `car NOT VISIBLE` within ~0.5 s; uncover → recovers after ~3 frames.
3. Nudge the camera slightly → the orange grid re-snaps (corner markers are re-detected every frame).
4. Rotate the car 90° → `head` shows the new cardinal (0=N, 90=E, 180=S, 270=W).

Press **q** or **ESC** to quit.

### 5.3 Web integration test

```powershell
# no hardware at all: simulated Pico + camera
python MS_03\MS_03_Team_49_Code\laptop_web\app.py --mock

# real Pico on USB-serial (close serial monitors first)
python MS_03\MS_03_Team_49_Code\laptop_web\app.py --port COM5

# real Pico, no camera (vision falls back to firmware position)
python MS_03\MS_03_Team_49_Code\laptop_web\app.py --port COM5 --no-vision
```

Open `http://127.0.0.1:5000`, code `4915`.

- The badge next to the grid reads **`vision: camera`** (real tracker), **`vision: mock`** (`--mock`), or **`vision: fallback`** (`--no-vision` / tracker failed to open).
- Drive one step: after `STEP_DONE` the status shows `SYNCED`, `DESYNC DETECTED`, or `car NOT VISIBLE` per §1.2.
- Regression without hardware: `python laptop_web\test_mock_flow.py` → must print `ALL PASSED`.

---

## 6. Running on a different laptop — checklist

1. `git pull` the repo.
2. Install Python 3.10+ (Anaconda fine) → `pip install opencv-contrib-python pyserial flask` (§3).
3. Plug in the USB webcam; close camera apps.
4. **Recalibrate** — `calibration.json` is tied to that camera/lens/position (§4). Copying someone else's JSON gives wrong cells.
5. Find the camera index: try `--camera 0`, then 1, 2… (`--debug` shows which index opened; the tracker auto-scans 0–3).
6. Run `--selftest` (must pass), then `--debug` walk-through (§5.2).
7. Run `app.py --port COM5` and confirm the `vision: camera` badge (§5.3).
8. If maze size ever changes, edit **`app/config.h`** first, then re-run `--gen-markers` + calibration (the tracker reads rows/cols from `config.h`).

---

## 7. Troubleshooting

| Symptom | Likely cause | Fix |
| :--- | :--- | :--- |
| `no usable webcam found` | Camera app holds it / wrong index / bad cable | Close Teams/Zoom; try `--camera 1`; replug USB |
| `No module named 'cv2.aruco'` or `AttributeError: aruco` | Installed `opencv-python` instead of contrib | `pip uninstall opencv-python` then `pip install opencv-contrib-python` |
| `ModuleNotFoundError: calibrate` / wrong Python | Ran with a different interpreter | Use the same `python` (e.g. Anaconda path) for calibrate, tracker, and app |
| `calibration.json not found` | Never calibrated on this laptop | Run §4; until then the tracker falls back to **live corner markers** (needs all 4 visible) or fails over to fallback in the app |
| Grid orange lines don't line up with maze | Camera moved / maze shifted / old calibration | Redo `--markers` (or `--click`) |
| Cells reported wrong by one | Corner marker misplaced or START/END orientation flipped | Check marker placement at exact corner centers; confirm `config.h` rows/cols; recalibrate |
| Flickers between two cells | Lighting/shadow on marker, camera vibrating | Improve lighting, fix camera mount; debounce (3 frames acquire / 5 change) already filters short flickers |
| `vision: fallback` badge although camera works | Tracker raised at start (index busy, missing JSON) | Console shows the exact error; rerun `--debug` to reproduce |
| Wrong/blurry heading only | Car marker not flat / printed off-square | Reprint ID 0 at 40 mm, 100% scale, flat on roof |
| pip upgraded OpenCV 5 / numpy 2 and things broke | Unpinned resolution | `pip install opencv-contrib-python==4.11.0.86 numpy==1.26.4` |

---

## 8. Quick reference — all commands

```powershell
cd MS_03\MS_03_Team_49_Code

# one-time per laptop
pip install opencv-contrib-python pyserial flask

# one-time per camera/maze setup
python laptop_vision\calibrate.py --gen-markers      # print marker PNGs
python laptop_vision\calibrate.py --markers          # live calibration (or --click / --image)

# tests
python laptop_vision\vision_tracker.py --selftest    # synthetic, no hardware
python laptop_vision\vision_tracker.py --debug       # live annotated window (q quits)

# full system
python laptop_web\app.py --mock                      # no hardware
python laptop_web\app.py --port COM5                 # real Pico + real camera
python laptop_web\app.py --port COM5 --no-vision     # real Pico, camera off
python laptop_web\test_mock_flow.py                  # regression (must be ALL PASSED)
```

---

## 9. Requirement traceability (Member 2)

| MS_03 requirement (Member 2) | Where |
| :--- | :--- |
| 4-point homography from corner markers **or** interactive clicks | `calibrate.py --markers` / `--click` / `--image`, `cv2.getPerspectiveTransform` |
| Printable marker helper | `calibrate.py --gen-markers` |
| Thread-safe `VisionTracker` with Contract B API | `vision_tracker.py` (`start/stop/get_latest_state`, lock-guarded state) |
| Debouncing, bounds check, lost-marker timeout | 3/5-frame debounce, `compute_cell` OOB reject, 0.5 s lost timeout |
| Outputs influencing the state machine | bridge `STEP_DONE` → `CELL r c` / `LOST` → `SYNCED` / `DESYNC` / `NOT_VISIBLE` |
| Edge cases: unclear input / missed detection / OOB | selftest cases [2][3][4]; unknown IDs ignored; no camera → graceful fallback |
| Independent test (every cell, occlusion, recovery) | `vision_tracker.py --selftest` — 21 checks, `ALL TESTS PASSED` |
