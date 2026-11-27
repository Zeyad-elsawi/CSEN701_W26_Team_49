# laptop_web — Logic Grid Car web UI (Member 1)

## Install (once)
```powershell
pip install flask pyserial opencv-contrib-python
```

## Run
```powershell
# 1) No hardware: simulated Pico + camera (mock controls appear in the page)
python MS_03\MS_03_Team_49_Code\laptop_web\app.py --mock

# 2) Real Pico on USB-serial (close any serial monitor first - only one program can hold the port)
python MS_03\MS_03_Team_49_Code\laptop_web\app.py --port COM5

# 3) Real Pico but no camera yet (vision falls back to "car is where firmware says")
python MS_03\MS_03_Team_49_Code\laptop_web\app.py --port COM5 --no-vision
```
Open http://127.0.0.1:5000. Keypad code: `4915`.

## Tests (no hardware)
```powershell
powershell -File MS_03\MS_03_Team_49_Code\comms\run_test.ps1     # C protocol parser/formatter
python MS_03\MS_03_Team_49_Code\laptop_web\test_mock_flow.py     # bridge + Flask API + mock Pico
```

## Files
| File | Role |
| :--- | :--- |
| `app.py` | Flask routes (`/api/state`, `/api/stream` SSE, `/api/key`, `/api/move`, `/api/reset`) |
| `serial_bridge.py` | Serial link, Pico-line parser, vision handshake (`STEP_DONE` -> `CELL r c` / `LOST`) |
| `mock_pico.py` | Simulated Pico + trackers used by `--mock` and as fallback |
| `templates/index.html`, `static/` | Browser UI |

Maze size is read from `app/config.h` (`MAZE_ROWS`, `MAZE_COLS`).
