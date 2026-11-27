# Evaluation — Team 49

Self-contained copy of what we demo at the evaluation. Nothing here modifies `MS_01/`, `MS_02/` or `MS_03/`.

| Folder / file | Source | What it is |
| :-- | :-- | :-- |
| `drivers/` | `MS_02_Team_49/MS_02_Team_49_Code/` | The 9 I/O drivers (button, buzzer, cap-touch, electromagnet, LCD, limit switch, motor, RGB LED, servo), as submitted in MS_02 |
| `laptop_web/` | `MS_03` Member 1 | Flask web UI + serial bridge + mock Pico |
| `laptop_vision/` | `MS_03` Member 2 | OpenCV/ArUco AI vision tracker + calibration + printable markers |
| `app/config.h` | `MS_03` | Grid size / constants. `laptop_web` and `laptop_vision` read `MAZE_ROWS/COLS` from here, so keep this path |
| `opencv_instruction.md` | `MS_03` | How to set up, calibrate and test the vision system |

Use Anaconda Prompt (`python` = Anaconda). Run from this folder.

## Evaluation requirements -> status

| # | Requirement | Where | Status |
| :-- | :-- | :-- | :-- |
| 1 | I/O drivers + all software | `drivers/`, `laptop_web/`, `laptop_vision/` | Drivers copied from MS_02. Web + vision run here (below). Firmware (`tasks/`, state machine) is **not** in this folder yet |
| 2 | Sequential subsystems work independently (SW + HW) | `drivers/` | Needs the physical board; each driver must be shown standalone |
| 3 | Updated statechart + concurrent behaviour, no empty functions, outputs shown as graphs/visuals | `MS_03/MS_03_Team_49_Diagram.slx` (Member 3) | **Not copied here**. Web UI state badge/log is the visual output |
| 4 | AI module integrated and operational | `laptop_vision/` + `laptop_web/` | Vision works against synthetic frames; real-camera + Pico test pending. Currently laptop<->Pico over USB-serial, not Wi-Fi — **confirm the approach with the instructor** |
| 5 | Hardware prototype with all sensors/actuators mounted | physical car | Not a software item |

## Commands that work from this folder

```powershell
python laptop_vision\vision_tracker.py --selftest   # AI module, no hardware: ALL TESTS PASSED
python laptop_web\test_mock_flow.py                 # web + protocol flow: ALL PASSED
python laptop_web\app.py --mock                     # web UI demo, no hardware -> http://127.0.0.1:5000 (code 4915)

# with webcam + printed markers
python laptop_vision\calibrate.py --markers
python laptop_vision\vision_tracker.py --debug

# with the Pico on USB-serial
python laptop_web\app.py --port COM5
```
