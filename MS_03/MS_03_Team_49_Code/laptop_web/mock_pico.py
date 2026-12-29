"""
Mock Pico + stand-in vision trackers for testing the web UI without hardware.

MockPico simulates the Pico side of Contract A (comms/protocol.h): it consumes
the laptop->Pico lines and emits the Pico->laptop lines, following the project
spec (keypad -> orb gating -> step -> vision verify -> desync / lost -> win).

Used by: `python laptop_web/app.py --mock`
Owner: Member 1.
"""

from __future__ import annotations

import threading
import time
from typing import Callable, Optional

STEP_SECONDS = 0.8      # simulated duration of one physical step
DESYNC_SECONDS = 1.0    # spec: re-enable controls after 1 s
REWARD_SECONDS = 2.0    # servo 90 deg for 2 s
CLUE_CODE = "4915"

# heading: 0=N (row-1), 1=E (col+1), 2=S (row+1), 3=W (col-1)
_DELTA = {0: (-1, 0), 1: (0, 1), 2: (1, 0), 3: (0, -1)}
_INV_STEP = {"U": "D", "D": "U", "L": "R", "R": "L", "SL": "SR", "SR": "SL"}


class MockPico:
    def __init__(self, emit: Callable[[str], None], rows: int, cols: int,
                 start: tuple, end: tuple,
                 walls: Optional[list] = None) -> None:
        self._emit_line = emit
        self.rows, self.cols = rows, cols
        self.start, self.end = start, end          # start=(r,c,h) end=(r,c)
        self._walls: set = set()
        for pair in (walls or []):
            a = (int(pair[0][0]), int(pair[0][1]))
            b = (int(pair[1][0]), int(pair[1][1]))
            self._walls.add((a, b))
            self._walls.add((b, a))
        self.lock = threading.RLock()
        self._gen = 0                               # bump to cancel timers
        self.orb = True
        self.slip_next = False                      # next step: car doesn't move
        self.camera_visible = True
        self._reset_state()

    # ------------------------------------------------------------ helpers
    def _reset_state(self) -> None:
        self.last_pre_reset_cam = (getattr(self, "cr", self.start[0]),
                                   getattr(self, "cc", self.start[1]))
        self.state = "KEYPAD_LOCKED"
        self.vr, self.vc, self.vh = self.start      # virtual (firmware) pose
        self.cr, self.cc = self.start[0], self.start[1]  # true (camera) cell
        self.abort = False
        self._history: list = []
        self._pending_nudge = ""

    def _emit(self, *lines: str) -> None:
        for line in lines:
            self._emit_line(line)

    def _set_state(self, name: str) -> None:
        self.state = name
        self._emit(f"STATE {name}")

    def _later(self, delay: float, fn: Callable[[], None]) -> None:
        gen = self._gen

        def run() -> None:
            with self.lock:
                if gen == self._gen:
                    fn()

        t = threading.Timer(delay, run)
        t.daemon = True
        t.start()

    def _is_wall(self, r1: int, c1: int, r2: int, c2: int) -> bool:
        return ((r1, c1), (r2, c2)) in self._walls

    def _clamp(self, r: int, c: int, fallback: tuple) -> tuple:
        if 0 <= r < self.rows and 0 <= c < self.cols \
                and not self._is_wall(fallback[0], fallback[1], r, c):
            return r, c
        return fallback

    # ------------------------------------------------------ line handling
    def handle(self, line: str) -> None:
        parts = line.strip().split(" ")
        if not parts or not parts[0]:
            return
        cmd, args = parts[0], parts[1:]
        with self.lock:
            if cmd == "PING":
                self._emit("PONG")
            elif cmd == "RESET":
                self._gen += 1
                self._reset_state()
                self._emit(f"AUTH {1 if self.orb else 0}", "STATE KEYPAD_LOCKED")
            elif cmd == "AUTO_RESET":
                self._on_auto_reset()
            elif cmd == "ASTEP":
                self._on_astep(args)
            elif cmd == "KEY":
                self._on_key(args)
            elif cmd == "MOVE":
                self._on_move(args)
            elif cmd == "NUDGE":
                self._on_nudge(args)
            elif cmd == "ORB":
                self._on_orb(args)
            elif cmd == "CELL":
                self._on_cell(args)
            elif cmd == "LOST":
                self._on_lost()
            elif cmd == "TRIM":
                pass
            else:
                self._emit("ERR BAD_CMD")

    def _on_key(self, args: list) -> None:
        if self.state != "KEYPAD_LOCKED":
            self._emit("ERR BAD_STATE")
            return
        if len(args) == 1 and args[0] == CLUE_CODE:
            self._emit("OK KEY", f"AUTH {1 if self.orb else 0}",
                       f"POS {self.vr} {self.vc} {self.vh}")
            self._set_state("READY")
        else:
            self._emit("ERR CODE_INVALID")

    def _on_astep(self, args: list) -> None:
        if self.state != "WON":
            self._emit("ERR NOT_AT_END")
            return
        if len(args) != 2 or args[0] not in "UDLR":
            self._emit("ERR BAD_CMD")
            return
        try:
            dur = int(args[1])
        except ValueError:
            self._emit("ERR BAD_CMD")
            return
        if not (80 <= dur <= 3000):
            self._emit("ERR BAD_CMD")
            return
        d = args[0]
        full = dur >= 500
        self._set_state("MOVING_STEP")

        def finish_astep() -> None:
            dr, dc = _DELTA[self.vh]
            move = (0, 0)
            if d == "U":
                if full:
                    move = (dr, dc)
            elif d == "D":
                if full:
                    move = (-dr, -dc)
            else:
                if full:
                    self.vh = (self.vh + (3 if d == "L" else 1)) % 4
            if full:
                self.vr, self.vc = self._clamp(self.vr + move[0], self.vc + move[1],
                                               (self.vr, self.vc))
            if self.slip_next:
                self.slip_next = False  # simulate wheel slip: camera sees no cell change
            elif d in ("U", "D"):
                step_delta = (dr, dc) if d == "U" else (-dr, -dc)
                self.cr, self.cc = self._clamp(self.cr + step_delta[0],
                                               self.cc + step_delta[1],
                                               (self.cr, self.cc))
            self._emit(f"POS {self.vr} {self.vc} {self.vh}", "STEP_DONE")
            self._set_state("WON")

        self._later(0.10, finish_astep)

    def _on_auto_reset(self) -> None:
        if self.state != "WON":
            self._emit("ERR NOT_AT_END")
            return
        if self._history:
            self._auto_steps = [_INV_STEP[s] for s in reversed(self._history)]
        else:
            self._auto_steps = ["D", "L", "D"]
        self._run_next_auto_step()

    def _run_next_auto_step(self) -> None:
        if not self._auto_steps:
            self._reset_state()
            self._emit(f"POS {self.vr} {self.vc} {self.vh}",
                       f"AUTH {1 if self.orb else 0}")
            self._set_state("KEYPAD_LOCKED")
            return
        d = self._auto_steps.pop(0)
        self._set_state("MOVING_STEP")

        def finish_one() -> None:
            dr, dc = _DELTA[self.vh]
            if d == "U":
                move = (dr, dc)
            elif d == "D":
                move = (-dr, -dc)
            elif d in ("L", "R"):
                move = (0, 0)
                self.vh = (self.vh + (3 if d == "L" else 1)) % 4
            else:
                move = (0, 0)
            nr, nc = self.vr + move[0], self.vc + move[1]
            if 0 <= nr < self.rows and 0 <= nc < self.cols \
                    and not self._is_wall(self.vr, self.vc, nr, nc):
                self.vr, self.vc = nr, nc
                self.cr, self.cc = nr, nc
            self._emit(f"POS {self.vr} {self.vc} {self.vh}")
            if self._auto_steps:
                self._later(0.18, self._run_next_auto_step)  # wait pause between auto-reset steps
            else:
                self._run_next_auto_step()

        self._later(0.25, finish_one)

    def _on_move(self, args: list) -> None:
        if self.state == "KEYPAD_LOCKED":
            self._emit("ERR BAD_STATE")
            return
        if not self.orb:
            self._emit("ERR AUTH_FAILED")
            return
        if self.state != "READY" or len(args) != 1 or args[0] not in "UDLR":
            return  # moving / paused / bad direction: ignored
        d = args[0]
        if d in ("U", "D"):
            dr, dc = _DELTA[self.vh]
            s = 1 if d == "U" else -1
            nr, nc = self.vr + s * dr, self.vc + s * dc
            if not (0 <= nr < self.rows and 0 <= nc < self.cols):
                if d == "U" and (self.vr, self.vc) == tuple(self.end):
                    nr, nc = self.vr, self.vc   # unlimited forward inside END cell
                else:
                    self._emit("ERR OUT_OF_BOUNDS")
                    return
            elif self._is_wall(self.vr, self.vc, nr, nc):
                self._emit("ERR WALL_BLOCKED")
                return
        self.abort = False
        self._set_state("MOVING_STEP")
        self._later(STEP_SECONDS, lambda: self._finish_step(d))

    def _on_nudge(self, args: list) -> None:
        if self.state == "KEYPAD_LOCKED":
            self._emit("ERR BAD_STATE")
            return
        if not self.orb:
            self._emit("ERR AUTH_FAILED")
            return
        if self.state != "READY" or len(args) != 1 or args[0] not in ("L", "R"):
            return
        self.abort = False
        self._pending_nudge = "SL" if args[0] == "L" else "SR"
        self._set_state("MOVING_STEP")
        self._later(0.18, self._finish_nudge)

    def _finish_nudge(self) -> None:
        if not self.abort and self._pending_nudge:
            self._history.append(self._pending_nudge)
        self._pending_nudge = ""
        self.abort = False
        self._set_state("READY")

    def _on_orb(self, args: list) -> None:
        if len(args) != 1 or args[0] not in ("0", "1"):
            self._emit("ERR BAD_CMD")
            return
        self.set_orb(args[0] == "1")

    def _finish_step(self, d: str) -> None:
        if self.abort:
            self.abort = False
            self._set_state("READY")
            return
        dr, dc = _DELTA[self.vh]
        if d == "U":
            move = (dr, dc)
        elif d == "D":
            move = (-dr, -dc)
        else:
            move = (0, 0)
            self.vh = (self.vh + (3 if d == "L" else 1)) % 4
        self.vr, self.vc = self._clamp(self.vr + move[0], self.vc + move[1],
                                       (self.vr, self.vc))
        if self.slip_next:
            self.slip_next = False          # wheels slipped: camera sees no move
        else:
            self._history.append(d)
            self.cr, self.cc = self._clamp(self.cr + move[0], self.cc + move[1],
                                           (self.cr, self.cc))
        self._emit(f"POS {self.vr} {self.vc} {self.vh}", "STEP_DONE")
        self._set_state("WAIT_VISION")

    def _on_cell(self, args: list) -> None:
        if self.state not in ("WAIT_VISION", "MARKER_LOST", "READY", "WON"):
            return
        try:
            r, c = int(args[0]), int(args[1])
            h = int(args[2]) if len(args) >= 3 else None
        except (ValueError, IndexError):
            self._emit("ERR BAD_CMD")
            return
        if h is not None and not (0 <= h <= 3):
            self._emit("ERR BAD_CMD")
            return
        heading_changed = (h is not None and h != self.vh)
        if heading_changed:
            self.vh = h
        if self.state in ("READY", "WON"):
            if (r, c) != (self.vr, self.vc) or heading_changed:
                self.vr, self.vc = r, c
                self._emit(f"POS {self.vr} {self.vc} {self.vh}")
            return
        if (r, c) == (self.vr, self.vc):
            if heading_changed:
                self._emit(f"POS {self.vr} {self.vc} {self.vh}")
            self._emit("STATUS SYNCED")
            self._set_state("READY")
        else:
            self.vr, self.vc = r, c         # snap virtual cell to camera cell
            self._emit(f"POS {r} {c} {self.vh}", "STATUS DESYNC")
            self._set_state("DESYNC_PAUSE")
            self._later(DESYNC_SECONDS, lambda: self._set_state("READY"))

    def _on_lost(self) -> None:
        if self.state in ("WAIT_VISION", "READY"):
            self._emit("STATUS NOT_VISIBLE")
            self._set_state("MARKER_LOST")

    def _reward(self) -> None:
        self._set_state("REWARD_SEQUENCE")

        def step_back() -> None:
            if self._history and self._history[-1] == "U":
                self._history.pop()
            dr, dc = _DELTA[self.vh]
            nr, nc = self._clamp(self.vr - dr, self.vc - dc, (self.vr, self.vc))
            self.vr, self.vc = nr, nc
            self.cr, self.cc = nr, nc
            self._emit(f"POS {self.vr} {self.vc} {self.vh}", "WIN")
            self._set_state("WON")

        self._later(REWARD_SECONDS, step_back)

    # --------------------------------------------- mock-only control hooks
    def set_orb(self, on: bool) -> None:
        with self.lock:
            self.orb = bool(on)
            self._emit(f"AUTH {1 if self.orb else 0}")
            if not self.orb and self.state == "MOVING_STEP":
                self.abort = True

    def force_slip(self) -> None:
        with self.lock:
            self.slip_next = True

    def set_marker_visible(self, visible: bool) -> None:
        with self.lock:
            self.camera_visible = bool(visible)

    def trigger_win(self) -> None:
        with self.lock:
            if self.state in ("KEYPAD_LOCKED", "REWARD_SEQUENCE", "WON"):
                return
            self.vr, self.vc = self.end
            self.cr, self.cc = self.end
            self._emit(f"POS {self.vr} {self.vc} {self.vh}")
            self._reward()


class MockTracker:
    """Vision tracker that reads the MockPico's 'true' car cell."""

    def __init__(self, pico: MockPico) -> None:
        self._pico = pico

    def start(self) -> None:
        pass

    def stop(self) -> None:
        pass

    def get_latest_state(self) -> dict:
        p = self._pico
        vis = p.camera_visible
        return {
            "visible": vis,
            "row": p.cr if vis else None,
            "col": p.cc if vis else None,
            "heading_deg": float(p.vh * 90) if vis else None,
            "raw_heading_deg": float(p.vh * 90) if vis else None,
            "timestamp": time.monotonic(),
        }


class FollowTracker:
    """Fallback tracker (no camera): always sees the car where firmware says."""

    def __init__(self, provider: Callable[[], Optional[tuple]]) -> None:
        self._provider = provider

    def start(self) -> None:
        pass

    def stop(self) -> None:
        pass

    def get_latest_state(self) -> dict:
        cell = self._provider()
        vis = cell is not None
        return {
            "visible": vis,
            "row": cell[0] if vis else None,
            "col": cell[1] if vis else None,
            "heading_deg": None,
            "timestamp": time.monotonic(),
        }
