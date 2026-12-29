"""
USB-serial bridge between the Flask web app, the Pico and the vision tracker.

  Browser <-> app.py <-> Bridge <-> (COM5 serial | MockPico)
                           +--> VisionTracker (Contract B, Member 2)

The Pico is authoritative: the bridge only mirrors what the Pico reports.
Contract A (line protocol) is documented in comms/protocol.h.
Owner: Member 1.
"""

from __future__ import annotations

import collections
import copy
import os
import queue
import re
import socket
import sys
import threading
import time
from typing import Optional

_CODE_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if _CODE_DIR not in sys.path:
    sys.path.insert(0, _CODE_DIR)

from laptop_web.mock_pico import FollowTracker, MockPico, MockTracker  # noqa: E402

# Exact UI strings required by the project spec.
MSG_CODE_INVALID = "CODE INVALID: ACCESS DENIED."
MSG_AUTH_FAILED = "AUTHENTICATION FAILED: PLACE HAND ON ORB TO ACTIVATE."
MSG_WIN = "You have successfully completed the maze!"
MSG_WALL_BLOCKED = "WALL BLOCKED: Path obstructed — turn around!"
MSG_OUT_OF_BOUNDS = "EDGE BLOCKED: Maze boundary — turn around!"
MSG_NOT_AT_END = "AUTO RESET is only available after pressing the limit switch!"

PING_PERIOD_S = 2.0
PONG_TIMEOUT_S = 6.0
LOST_RESEND_S = 1.0
STALE_READING_S = 1.0
FRESH_WAIT_S = 0.5
POST_STEP_SETTLE_S = 0.25   # wait for physical car + camera debounce after STEP_DONE
POSE_SYNC_PERIOD_S = 0.40   # throttle live ArUco cell/heading sync while READY

_DIR_TO_CMD = {"up": "U", "down": "D", "left": "L", "right": "R"}
_NUDGE_TO_CMD = {"slight_left": "L", "slight_right": "R"}
_BLOCKING_STATES = {"MOVING_STEP"}


def _heading_deg_to_idx(deg) -> Optional[int]:
    """Convert ArUco heading degrees (0=N, 90=E, 180=S, 270=W) to 0..3."""
    if deg is None:
        return None
    return int(round(float(deg) / 90.0)) % 4


def load_maze_config() -> dict:
    """Read maze dimensions, start/end, and hardcoded walls from app/config.h."""
    rows, cols = 3, 2
    start_r, start_c, start_h = 2, 1, 3
    end_r, end_c = 0, 0
    walls: list = []
    path = os.path.join(_CODE_DIR, "app", "config.h")
    try:
        with open(path, "r", encoding="utf-8") as f:
            text = f.read()

        def _parse_int(name: str, default: int) -> int:
            m = re.search(rf"#define\s+{name}\s+(\d+)u?", text)
            return int(m.group(1)) if m else default

        rows = _parse_int("MAZE_ROWS", rows)
        cols = _parse_int("MAZE_COLS", cols)
        start_r = _parse_int("MAZE_START_ROW", rows - 1)
        start_c = _parse_int("MAZE_START_COL", 1)
        start_h = _parse_int("MAZE_START_HEADING", 3)
        end_r = _parse_int("MAZE_END_ROW", 0)
        end_c = _parse_int("MAZE_END_COL", 0)
        trim_l = _parse_int("DRIVE_LEFT_PWM", 195)
        trim_r = _parse_int("DRIVE_RIGHT_PWM", 215)
        pivot_l_ms = _parse_int("PIVOT_LEFT_90_DEG_MS", 950)
        pivot_r_ms = _parse_int("PIVOT_RIGHT_90_DEG_MS", 750)

        m_walls = re.search(r"#define\s+MAZE_WALLS_INIT\s+\{(.+)\}", text)
        if m_walls:
            for a, b, c, d in re.findall(
                r"\{\s*(\d+)u?\s*,\s*(\d+)u?\s*,\s*(\d+)u?\s*,\s*(\d+)u?\s*\}",
                m_walls.group(1),
            ):
                walls.append([[int(a), int(b)], [int(c), int(d)]])
    except OSError:
        trim_l, trim_r = 195, 215
        pivot_l_ms, pivot_r_ms = 950, 750
    return {
        "rows": rows,
        "cols": cols,
        "start": [start_r, start_c, start_h],
        "end": [end_r, end_c],
        "walls": walls,
        "trim_left": trim_l,
        "trim_right": trim_r,
        "pivot_left_ms": pivot_l_ms,
        "pivot_right_ms": pivot_r_ms,
    }


def make_tracker(no_vision: bool, fallback_provider, camera_index: int = 0):
    """Return (tracker, source). Falls back to FollowTracker if M2 isn't ready."""
    if not no_vision:
        try:
            from laptop_vision.vision_tracker import VisionTracker
            cfg = load_maze_config()
            tracker = VisionTracker(camera_index=camera_index,
                                    maze_rows=cfg["rows"], maze_cols=cfg["cols"])
            tracker.start()
            return tracker, "camera"
        except NotImplementedError:
            print("[bridge] WARNING: VisionTracker not implemented yet -> "
                  "using fallback tracker (no camera).")
        except Exception as exc:  # camera missing, cv2 error, ...
            print(f"[bridge] WARNING: vision unavailable ({exc}) -> "
                  "using fallback tracker (no camera).")
    return FollowTracker(fallback_provider), "fallback"


class BaseBridge:
    mode = "real"

    def __init__(self, tracker=None, vision_source: str = "fallback") -> None:
        self.maze = load_maze_config()
        self.tracker = tracker
        self.vision_source = vision_source
        self._lock = threading.RLock()
        self._tx_lock = threading.Lock()
        self._subs: list = []
        self._log = collections.deque(maxlen=200)
        self._running = False
        self._lost_sent = False
        self._last_lost_ts = 0.0
        self._last_pose_sync_ts = 0.0
        self._last_visible = True
        self._auto_returning = False
        self._auto_cancel = threading.Event()
        self._auto_step_done = threading.Event()
        self._auto_bad_cmd = threading.Event()
        self._state = self._initial_state()

    # ------------------------------------------------------------- state
    def _initial_state(self) -> dict:
        s = self.maze["start"]
        return {
            "phase": "locked",          # locked | play | won
            "state_name": "KEYPAD_LOCKED",
            "row": s[0], "col": s[1], "heading": s[2],
            "orb": None,                # True / False / None (unknown)
            "vision": None,             # SYNCED | DESYNC | NOT_VISIBLE | None
            "message": "", "message_seq": 0,
            "moving": False,
            "link": "disconnected",
            "trim_left": self.maze.get("trim_left", 195),
            "trim_right": self.maze.get("trim_right", 215),
            "pivot_left_ms": self.maze.get("pivot_left_ms", 950),
            "pivot_right_ms": self.maze.get("pivot_right_ms", 750),
        }

    def snapshot(self) -> dict:
        with self._lock:
            snap = copy.deepcopy(self._state)
            if self._auto_returning:
                snap["moving"] = True
        snap["mode"] = self.mode
        snap["vision_source"] = self.vision_source
        snap["config"] = self.maze
        return snap

    def log_lines(self) -> list:
        with self._lock:
            return list(self._log)

    def subscribe(self) -> "queue.Queue":
        q: queue.Queue = queue.Queue(maxsize=50)
        with self._lock:
            self._subs.append(q)
        return q

    def unsubscribe(self, q) -> None:
        with self._lock:
            if q in self._subs:
                self._subs.remove(q)

    def _notify(self) -> None:
        for q in list(self._subs):
            try:
                q.put_nowait(True)
            except queue.Full:
                pass

    def _update(self, **kw) -> None:
        with self._lock:
            changed = any(self._state.get(k) != v for k, v in kw.items())
            self._state.update(kw)
        if changed:
            self._notify()

    def _set_message(self, text: str) -> None:
        with self._lock:
            self._state["message"] = text
            self._state["message_seq"] += 1
        self._notify()

    def _add_log(self, text: str) -> None:
        with self._lock:
            self._log.append(text)

    # ------------------------------------------------- Pico -> laptop lines
    def handle_line(self, raw: str) -> None:
        line = raw.strip()
        if not line:
            return
        self._add_log("< " + line)
        if line.startswith("#"):
            print("[pico]", line[1:].strip())
            return
        try:
            self._dispatch(line.split(" "))
        except Exception as exc:  # never let a bad line kill the reader
            self._add_log(f"! parse error on '{line}': {exc}")

    def _dispatch(self, t: list) -> None:
        cmd = t[0]
        rows, cols = self.maze["rows"], self.maze["cols"]
        if cmd == "OK" and t[1:] == ["KEY"]:
            self._update(phase="play")
            self._set_message("")
        elif cmd == "ERR" and t[1:] == ["CODE_INVALID"]:
            self._set_message(MSG_CODE_INVALID)
        elif cmd == "ERR" and t[1:] == ["AUTH_FAILED"]:
            self._set_message(MSG_AUTH_FAILED)
        elif cmd == "ERR" and t[1:] == ["WALL_BLOCKED"]:
            self._set_message(MSG_WALL_BLOCKED)
        elif cmd == "ERR" and t[1:] == ["OUT_OF_BOUNDS"]:
            self._set_message(MSG_OUT_OF_BOUNDS)
        elif cmd == "ERR" and t[1:] == ["NOT_AT_END"]:
            self._set_message(MSG_NOT_AT_END)
        elif cmd == "ERR":
            if self._auto_returning and t[1:] == ["BAD_CMD"]:
                self._auto_bad_cmd.set()
                self._auto_step_done.set()
            else:
                self._set_message("Pico error: " + " ".join(t[1:])[:40])
        elif cmd == "AUTH" and len(t) == 2 and t[1] in ("0", "1"):
            self._update(orb=(t[1] == "1"))
        elif cmd == "POS" and len(t) == 4:
            r, c, h = int(t[1]), int(t[2]), int(t[3])
            if 0 <= r < rows and 0 <= c < cols and 0 <= h <= 3:
                self._update(row=r, col=c, heading=h)
        elif cmd == "STEP_DONE":
            if self._auto_returning:
                self._auto_step_done.set()
            else:
                threading.Thread(target=self._vision_handshake, daemon=True).start()
        elif cmd == "STATUS" and len(t) == 2 and t[1] in (
                "SYNCED", "DESYNC", "NOT_VISIBLE"):
            self._update(vision=t[1])
        elif cmd == "WIN":
            self._update(phase="won")
            self._set_message(MSG_WIN)
        elif cmd == "STATE" and len(t) == 2:
            self._on_state(t[1])
        elif cmd == "PONG":
            pass
        else:
            self._add_log("! unknown line: " + " ".join(t))

    def _on_state(self, name: str) -> None:
        with self._lock:
            prev = self._state["state_name"]
        kw = {"state_name": name, "moving": name in _BLOCKING_STATES}
        if name == "KEYPAD_LOCKED":
            self._auto_returning = False
            kw.update(phase="locked", vision=None)
            self._lost_sent = False
        elif name == "WON":
            if not self._auto_returning:
                kw["phase"] = "won"
            else:
                kw["phase"] = "play"
                kw["moving"] = True
        else:
            with self._lock:
                if self._state["phase"] == "locked":
                    kw["phase"] = "play"   # page/bridge joined mid-game
                elif self._state["phase"] == "won" and name == "MOVING_STEP":
                    kw["phase"] = "play"   # hide win overlay during auto-reset return
        if name == "READY" and prev in ("DESYNC_PAUSE", "MARKER_LOST"):
            kw["vision"] = "SYNCED"        # recovered / snapped to camera
        if name != "MARKER_LOST" and prev == "MARKER_LOST":
            self._lost_sent = False
        self._update(**kw)

    # ------------------------------------------------ laptop -> Pico lines
    def _write(self, line: str) -> bool:  # overridden
        raise NotImplementedError

    def send(self, line: str) -> bool:
        ok = self._write(line)
        self._add_log(("> " if ok else "x ") + line)
        return ok

    def submit_key(self, code: str) -> bool:
        if not (isinstance(code, str) and len(code) == 4 and code.isascii()
                and code.isdigit()):
            return False
        return self.send(f"KEY {code}")

    def submit_move(self, direction: str) -> bool:
        cmd = _DIR_TO_CMD.get(direction)
        if cmd:
            return self.send(f"MOVE {cmd}")
        nudge = _NUDGE_TO_CMD.get(direction)
        if nudge:
            return self.send(f"NUDGE {nudge}")
        return False

    def submit_orb(self, on: bool) -> bool:
        return self.send("ORB 1" if on else "ORB 0")

    def submit_reset(self) -> bool:
        self._auto_returning = False
        ok = self.send("RESET")
        self._lost_sent = False
        s = self.maze["start"]
        self._update(phase="locked", state_name="KEYPAD_LOCKED", vision=None,
                     moving=False, row=s[0], col=s[1], heading=s[2])
        self._set_message("")
        return ok

    def submit_auto_reset(self) -> tuple:
        """Trigger deterministic 5-step firmware auto-reset (R, R, Right, F, Left with pauses)."""
        with self._lock:
            phase = self._state["phase"]
            sname = self._state["state_name"]
        at_won = (phase == "won" or sname == "WON")
        if not at_won:
            self._set_message(MSG_NOT_AT_END)
            return False, "not_at_end"
        if not self.send("AUTO_RESET"):
            return False, "disconnected"
        self._auto_returning = True
        self._update(phase="play", moving=True)
        self._set_message("Auto-returning to START (replaying inverse steps)...")
        return True, ""

    def submit_trim(self, left_pwm: int, right_pwm: int,
                    pivot_left_ms: Optional[int] = None,
                    pivot_right_ms: Optional[int] = None) -> bool:
        """Update live Left/Right PWM (0..255) and Left/Right 90-deg turn durations (ms)."""
        l_val = max(0, min(255, int(left_pwm)))
        r_val = max(0, min(255, int(right_pwm)))
        with self._lock:
            pl_val = self._state.get("pivot_left_ms", 950)
            pr_val = self._state.get("pivot_right_ms", 750)
        if pivot_left_ms is not None:
            pl_val = max(150, min(3000, int(pivot_left_ms)))
        if pivot_right_ms is not None:
            pr_val = max(150, min(3000, int(pivot_right_ms)))
        ok = self.send(f"TRIM {l_val} {r_val} {pl_val} {pr_val}")
        self._update(trim_left=l_val, trim_right=r_val,
                     pivot_left_ms=pl_val, pivot_right_ms=pr_val)
        return ok

    # --------------------------------------------------- vision (Contract B)
    def _read_vision(self) -> Optional[dict]:
        if self.tracker is None:
            return None
        try:
            return self.tracker.get_latest_state()
        except Exception as exc:
            self._add_log(f"! tracker error: {exc}")
            return None

    def _send_cell_or_lost(self, st: Optional[dict]) -> None:
        if st and st.get("visible") and st.get("row") is not None \
                and st.get("col") is not None:
            self._lost_sent = False
            h = _heading_deg_to_idx(st.get("heading_deg"))
            if h is not None:
                self.send(f"CELL {int(st['row'])} {int(st['col'])} {h}")
            else:
                self.send(f"CELL {int(st['row'])} {int(st['col'])}")
        else:
            self._lost_sent = True
            self._last_lost_ts = time.monotonic()
            self.send("LOST")

    def _vision_handshake(self) -> None:
        """After STEP_DONE: wait briefly to settle, then report camera cell+heading (or LOST)."""
        if self.vision_source == "camera":
            time.sleep(POST_STEP_SETTLE_S)
        st = self._read_vision()
        deadline = time.monotonic() + FRESH_WAIT_S
        while st and time.monotonic() - st.get("timestamp", 0) > STALE_READING_S \
                and time.monotonic() < deadline:
            time.sleep(0.05)
            st = self._read_vision()
        self._send_cell_or_lost(st)

    def _watch_loop(self) -> None:
        """Send LOST when marker disappears; CELL+heading on recovery or live ArUco change."""
        while self._running:
            time.sleep(0.1)
            with self._lock:
                phase = self._state["phase"]
                name = self._state["state_name"]
                cur_r = self._state["row"]
                cur_c = self._state["col"]
                cur_h = self._state["heading"]
            if phase != "play" or name in _BLOCKING_STATES or name == "WON":
                continue
            st = self._read_vision()
            visible = bool(st and st.get("visible"))
            now = time.monotonic()
            if not visible:
                if self._last_visible or (
                        self._lost_sent and now - self._last_lost_ts > LOST_RESEND_S):
                    self._send_cell_or_lost(None)
            elif self._lost_sent:
                self._last_pose_sync_ts = now
                self._send_cell_or_lost(st)     # recovered
            elif self.vision_source == "camera" and name == "READY" \
                    and now - self._last_pose_sync_ts >= POSE_SYNC_PERIOD_S:
                cam_r = st.get("row")
                cam_c = st.get("col")
                cam_h = _heading_deg_to_idx(st.get("heading_deg"))
                if (cam_r is not None and cam_c is not None) and (
                        (int(cam_r), int(cam_c)) != (cur_r, cur_c)
                        or (cam_h is not None and cam_h != cur_h)):
                    self._last_pose_sync_ts = now
                    self._send_cell_or_lost(st)
            self._last_visible = visible

    # ------------------------------------------------------------ lifecycle
    def start(self) -> None:
        self._running = True
        threading.Thread(target=self._watch_loop, daemon=True).start()

    def stop(self) -> None:
        self._running = False
        if self.tracker is not None:
            try:
                self.tracker.stop()
            except Exception:
                pass


class SerialBridge(BaseBridge):
    mode = "real"

    def __init__(self, port: str, baud: int, **kw) -> None:
        super().__init__(**kw)
        self.port, self.baud = port, baud
        self._ser = None
        self._last_rx = 0.0

    def start(self) -> None:
        super().start()
        threading.Thread(target=self._reader_loop, daemon=True).start()
        threading.Thread(target=self._heartbeat_loop, daemon=True).start()

    def _close(self) -> None:
        ser, self._ser = self._ser, None
        if ser is not None:
            try:
                ser.close()
            except Exception:
                pass
        self._update(link="disconnected")

    def _reader_loop(self) -> None:
        try:
            import serial
            from serial.tools import list_ports
        except ImportError:
            print("[bridge] pyserial missing: run  pip install pyserial")
            return
        buf = b""
        warned = False
        while self._running:
            if self._ser is None:
                try:
                    self._ser = serial.Serial(self.port, self.baud, timeout=0.1)
                    self._last_rx = time.monotonic()
                    self._update(link="connected")
                    print(f"[bridge] opened {self.port} @ {self.baud}")
                    self._write("RESET")  # sync Pico to KEYPAD_LOCKED on fresh connect
                    warned = False
                    buf = b""
                except (serial.SerialException, OSError) as exc:
                    self._update(link="disconnected")
                    if not warned:
                        ports = ", ".join(p.device for p in list_ports.comports())
                        print(f"[bridge] cannot open {self.port}: {exc}. "
                              f"Available: {ports or 'none'}")
                        warned = True
                    time.sleep(1.0)
                    continue
            try:
                data = self._ser.read(self._ser.in_waiting or 1)
            except (serial.SerialException, OSError):
                print("[bridge] serial link lost, retrying...")
                self._close()
                continue
            if not data:
                continue
            buf += data
            if len(buf) > 1024 and b"\n" not in buf:
                buf = b""                       # garbage guard
            while b"\n" in buf:
                raw, buf = buf.split(b"\n", 1)
                self._last_rx = time.monotonic()
                self._update(link="connected")
                self.handle_line(raw.decode("ascii", "replace"))

    def _heartbeat_loop(self) -> None:
        while self._running:
            time.sleep(PING_PERIOD_S)
            if self._ser is None:
                continue
            self._write("PING")
            if time.monotonic() - self._last_rx > PONG_TIMEOUT_S:
                self._update(link="disconnected")

    def _write(self, line: str) -> bool:
        ser = self._ser
        if ser is None:
            return False
        try:
            with self._tx_lock:
                ser.write((line + "\n").encode("ascii"))
            return True
        except Exception:
            self._close()
            return False

    def stop(self) -> None:
        super().stop()
        self._close()


class TcpBridge(BaseBridge):
    """Wi-Fi TCP transport (laptop <-> Pico 2 W on port 4242, exact same Contract A)."""
    mode = "real"

    def __init__(self, host: str, tcp_port: int = 4242, **kw) -> None:
        super().__init__(**kw)
        self.host = host
        self.tcp_port = tcp_port
        self._sock: Optional[socket.socket] = None
        self._last_rx = 0.0

    def start(self) -> None:
        super().start()
        threading.Thread(target=self._reader_loop, daemon=True).start()
        threading.Thread(target=self._heartbeat_loop, daemon=True).start()

    def _close(self) -> None:
        s, self._sock = self._sock, None
        if s is not None:
            try:
                s.close()
            except Exception:
                pass
        self._update(link="disconnected")

    def _reader_loop(self) -> None:
        buf = b""
        warned = False
        while self._running:
            if self._sock is None:
                try:
                    s = socket.create_connection((self.host, self.tcp_port), timeout=2.0)
                    s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
                    s.settimeout(0.2)
                    self._sock = s
                    self._last_rx = time.monotonic()
                    self._update(link="connected")
                    print(f"[bridge] connected via Wi-Fi to {self.host}:{self.tcp_port}")
                    self._write("RESET")  # sync Pico to KEYPAD_LOCKED on fresh connect
                    warned = False
                    buf = b""
                except OSError as exc:
                    self._update(link="disconnected")
                    if not warned:
                        print(f"[bridge] waiting for Pico Wi-Fi at "
                              f"{self.host}:{self.tcp_port} ({exc})")
                        warned = True
                    time.sleep(1.0)
                    continue
            try:
                data = self._sock.recv(256)
            except socket.timeout:
                continue
            except OSError:
                print("[bridge] Wi-Fi TCP link lost, retrying...")
                self._close()
                continue
            if not data:
                print("[bridge] Pico closed Wi-Fi TCP link, retrying...")
                self._close()
                continue
            buf += data
            if len(buf) > 1024 and b"\n" not in buf:
                buf = b""
            while b"\n" in buf:
                raw, buf = buf.split(b"\n", 1)
                self._last_rx = time.monotonic()
                self._update(link="connected")
                self.handle_line(raw.decode("ascii", "replace"))

    def _heartbeat_loop(self) -> None:
        while self._running:
            time.sleep(PING_PERIOD_S)
            if self._sock is None:
                continue
            self._write("PING")
            if time.monotonic() - self._last_rx > PONG_TIMEOUT_S:
                self._update(link="disconnected")
                self._close()

    def _write(self, line: str) -> bool:
        s = self._sock
        if s is None:
            return False
        try:
            with self._tx_lock:
                s.sendall((line + "\n").encode("ascii"))
            return True
        except OSError:
            self._close()
            return False

    def stop(self) -> None:
        super().stop()
        self._close()


class MockBridge(BaseBridge):
    mode = "mock"

    def __init__(self) -> None:
        super().__init__(tracker=None, vision_source="mock")
        m = self.maze
        self.pico = MockPico(self.handle_line, m["rows"], m["cols"],
                             tuple(m["start"]), tuple(m["end"]),
                             walls=m.get("walls", []))
        self.tracker = MockTracker(self.pico)
        self._state["link"] = "mock"

    def _write(self, line: str) -> bool:
        threading.Thread(target=self.pico.handle, args=(line,), daemon=True).start()
        return True


def build_bridge(mock: bool, port: str, baud: int, no_vision: bool,
                 camera_index: int = 0,
                 host: Optional[str] = None,
                 tcp_port: int = 4242) -> BaseBridge:
    if mock:
        return MockBridge()
    holder: dict = {}
    tracker, source = make_tracker(
        no_vision,
        lambda: (lambda s: (s["row"], s["col"]))(holder["b"].snapshot()),
        camera_index=camera_index,
    )
    if host:
        bridge: BaseBridge = TcpBridge(host, tcp_port, tracker=tracker, vision_source=source)
    else:
        bridge = SerialBridge(port, baud, tracker=tracker, vision_source=source)
    holder["b"] = bridge
    return bridge
