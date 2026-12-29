"""
Automated check of the web stack in --mock mode (no hardware, no browser).
Run:  python laptop_web/test_mock_flow.py
"""

from __future__ import annotations

import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from laptop_web.app import create_app  # noqa: E402
from laptop_web.serial_bridge import (MSG_AUTH_FAILED, MSG_CODE_INVALID,  # noqa: E402
                                      MSG_OUT_OF_BOUNDS, MSG_WALL_BLOCKED,
                                      MSG_WIN, MockBridge)

failures = 0


def check(name: str, cond: bool) -> None:
    global failures
    print(("PASS  " if cond else "FAIL  ") + name)
    if not cond:
        failures += 1


def wait_for(bridge, pred, timeout=4.0) -> bool:
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        if pred(bridge.snapshot()):
            return True
        time.sleep(0.05)
    return False


def main() -> int:
    b = MockBridge()
    b.start()
    app = create_app(b)
    c = app.test_client()
    rows, cols = b.maze["rows"], b.maze["cols"]
    start, end = b.maze["start"], b.maze["end"]

    # --- API validation
    check("bad code rejected (3 digits)", c.post("/api/key", json={"code": "123"}).status_code == 400)
    check("bad code rejected (letters)", c.post("/api/key", json={"code": "12a4"}).status_code == 400)
    check("non-JSON rejected", c.post("/api/key", data="x").status_code == 400)
    check("bad dir rejected", c.post("/api/move", json={"dir": "north"}).status_code == 400)
    check("mock endpoint exists in mock mode", c.post("/api/mock/orb", json={"on": True}).status_code == 200)

    # --- Phase 1
    c.post("/api/key", json={"code": "1111"})
    check("wrong code message", wait_for(b, lambda s: s["message"] == MSG_CODE_INVALID))
    check("still locked", b.snapshot()["phase"] == "locked")
    c.post("/api/key", json={"code": "4915"})
    check("4915 unlocks", wait_for(b, lambda s: s["phase"] == "play" and s["state_name"] == "READY"))
    check("car at START", [b.snapshot()[k] for k in ("row", "col", "heading")] == start)

    # --- Orb gating (both mock hook and live /api/orb toggle button)
    check("bad /api/orb payload rejected", c.post("/api/orb", json={"on": "yes"}).status_code == 400)
    check("/api/orb off accepted", c.post("/api/orb", json={"on": False}).status_code == 200)
    check("orb off reported", wait_for(b, lambda s: s["orb"] is False))
    seq = b.snapshot()["message_seq"]
    c.post("/api/move", json={"dir": "up"})
    check("auth failed message", wait_for(b, lambda s: s["message"] == MSG_AUTH_FAILED and s["message_seq"] > seq))
    seq = b.snapshot()["message_seq"]
    c.post("/api/move", json={"dir": "slight_left"})
    check("slight turn also gated by orb", wait_for(b, lambda s: s["message"] == MSG_AUTH_FAILED and s["message_seq"] > seq))
    check("/api/orb on accepted", c.post("/api/orb", json={"on": True}).status_code == 200)
    check("orb on reported", wait_for(b, lambda s: s["orb"] is True))

    # --- ~15% low-PWM Slight Left & Slight Right fine rotation (keeps cell & 90-deg heading)
    pose_before = [b.snapshot()[k] for k in ("row", "col", "heading")]
    check("slight_left accepted", c.post("/api/move", json={"dir": "slight_left"}).status_code == 200)
    check("slight_left returns to READY unchanged pose", wait_for(b, lambda s: s["state_name"] == "READY" and not s["moving"]) and [b.snapshot()[k] for k in ("row", "col", "heading")] == pose_before)
    check("slight_right accepted", c.post("/api/move", json={"dir": "slight_right"}).status_code == 200)
    check("slight_right returns to READY unchanged pose", wait_for(b, lambda s: s["state_name"] == "READY" and not s["moving"]) and [b.snapshot()[k] for k in ("row", "col", "heading")] == pose_before)

    # --- Hardcoded wall & edge protection at START (2,1) starting facing West (3)
    check("car starts looking left (West = 3)", start == [2, 1, 3])
    seq = b.snapshot()["message_seq"]
    c.post("/api/move", json={"dir": "down"})         # blocked by right board edge behind West-facing START
    check("right edge blocks DOWN from West-facing START", wait_for(b, lambda s: s["message"] == MSG_OUT_OF_BOUNDS and s["message_seq"] > seq))

    c.post("/api/move", json={"dir": "right"})        # pivot right to face North (Wall 1 ahead)
    check("pivoted to face North", wait_for(b, lambda s: s["heading"] == 0 and s["state_name"] == "READY"))
    seq = b.snapshot()["message_seq"]
    c.post("/api/move", json={"dir": "up"})           # blocked by Wall 1: (1,1) <-> (2,1)
    check("wall 1 blocks UP when facing North at START", wait_for(b, lambda s: s["message"] == MSG_WALL_BLOCKED and s["message_seq"] > seq))
    check("car did not move through wall", [b.snapshot()[k] for k in ("row", "col", "heading")] == [2, 1, 0])

    # --- Valid move + vision SYNCED: pivot left back to West (3) -> UP moves (2,1) -> (2,0)
    c.post("/api/move", json={"dir": "left"})
    check("pivoted to face West", wait_for(b, lambda s: s["heading"] == 3 and s["state_name"] == "READY"))
    c.post("/api/move", json={"dir": "up"})
    check("moving state", wait_for(b, lambda s: s["moving"], 2.0))
    check("synced after step", wait_for(b, lambda s: s["vision"] == "SYNCED" and s["state_name"] == "READY"))
    check("moved to (2,0)", (b.snapshot()["row"], b.snapshot()["col"]) == (2, 0))

    # --- Desync: pivot right (North) -> slip + UP toward open (1,0)
    c.post("/api/move", json={"dir": "right"})        # pivot to face North
    wait_for(b, lambda s: s["heading"] == 0 and s["state_name"] == "READY")
    c.post("/api/mock/slip")
    c.post("/api/move", json={"dir": "up"})           # row-1 virtually, camera slips
    check("desync detected", wait_for(b, lambda s: s["state_name"] == "DESYNC_PAUSE", 5.0))
    check("desync recovers to READY", wait_for(b, lambda s: s["state_name"] == "READY" and s["vision"] == "SYNCED", 4.0))

    # --- Marker lost / recovered
    c.post("/api/mock/marker", json={"visible": False})
    check("marker lost", wait_for(b, lambda s: s["state_name"] == "MARKER_LOST", 3.0))
    c.post("/api/mock/marker", json={"visible": True})
    check("marker recovered", wait_for(b, lambda s: s["state_name"] == "READY", 3.0))

    # --- Auto-reset rejected when NOT at reward end (and even inside END cell before limit switch!)
    check("auto_reset blocked away from end", c.post("/api/auto_reset").status_code == 400)

    # --- Drive into END cell (0,0): (2,0) -> (1,0) -> (0,0), then unlimited forward inside (0,0)
    c.post("/api/move", json={"dir": "up"})           # (2,0) -> (1,0)
    wait_for(b, lambda s: (s["row"], s["col"]) == (1, 0) and s["state_name"] == "READY", 4.0)
    c.post("/api/move", json={"dir": "up"})           # (1,0) -> (0,0)
    check("arrived at END cell (0,0) in READY", wait_for(b, lambda s: (s["row"], s["col"]) == tuple(end) and s["state_name"] == "READY", 4.0))
    check("auto_reset still blocked before limit switch pressed", c.post("/api/auto_reset").status_code == 400)
    c.post("/api/move", json={"dir": "up"})           # unlimited extra forward inside (0,0)
    check("unlimited forward in END cell stays in (0,0)", wait_for(b, lambda s: s["moving"], 2.0) and wait_for(b, lambda s: (s["row"], s["col"]) == tuple(end) and s["state_name"] == "READY", 4.0))

    # --- Live wheel & independent Left/Right 90-deg turn trim endpoint
    check("trim endpoint updates L/R PWM + L/R pivot_ms", c.post("/api/trim", json={"left": 175, "right": 255, "pivot_left_ms": 1650, "pivot_right_ms": 850}).status_code == 200 and b.snapshot()["trim_left"] == 175 and b.snapshot()["pivot_left_ms"] == 1650)

    # --- Limit switch Win -> 1 step back to (1,0) + 5-step Auto-Reset (R, R, Right, F, Left with waits -> START)
    c.post("/api/mock/win")
    check("win message after 1-step-back to (1,0)", wait_for(b, lambda s: s["phase"] == "won" and s["message"] == MSG_WIN and (s["row"], s["col"]) == (1, 0), 5.0))
    check("auto_reset accepted after limit win", c.post("/api/auto_reset").status_code == 200)
    check("auto_reset -> locked after replaying recorded inverse steps", wait_for(b, lambda s: s["phase"] == "locked" and s["state_name"] == "KEYPAD_LOCKED", 8.0))
    check("auto_reset -> START (2,1, West)", b.pico.last_pre_reset_cam == (start[0], start[1]) and [b.snapshot()[k] for k in ("row", "col", "heading")] == start)

    # --- Immediate Reset (still available for sync)
    c.post("/api/reset")
    check("reset -> locked", wait_for(b, lambda s: s["phase"] == "locked" and s["state_name"] == "KEYPAD_LOCKED"))
    check("reset -> START", [b.snapshot()[k] for k in ("row", "col", "heading")] == start)
    check("index page served", b"START" in c.get("/").data)
    check("state endpoint has config", c.get("/api/state").get_json()["config"]["rows"] == rows)

    # --- Garbage lines never crash the bridge
    for junk in ("POS 99 99 9", "POS a b c", "STATUS ???", "AUTH 7", "# debug", "\x00\x01", "STATE"):
        b.handle_line(junk)
    check("bridge survives junk lines", b.snapshot()["phase"] == "locked")

    b.stop()
    print(f"\n{'ALL PASSED' if failures == 0 else str(failures) + ' FAILED'}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
