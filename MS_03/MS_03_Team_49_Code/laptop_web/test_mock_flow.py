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

    # --- Orb gating
    c.post("/api/mock/orb", json={"on": False})
    check("orb off reported", wait_for(b, lambda s: s["orb"] is False))
    seq = b.snapshot()["message_seq"]
    c.post("/api/move", json={"dir": "up"})
    check("auth failed message", wait_for(b, lambda s: s["message"] == MSG_AUTH_FAILED and s["message_seq"] > seq))
    c.post("/api/mock/orb", json={"on": True})

    # --- Move + vision SYNCED (start (rows-1,0) facing N -> up = row-1)
    c.post("/api/move", json={"dir": "up"})
    check("moving state", wait_for(b, lambda s: s["moving"], 2.0))
    check("synced after step", wait_for(b, lambda s: s["vision"] == "SYNCED" and s["state_name"] == "READY"))
    check("row decreased", b.snapshot()["row"] == start[0] - 1)

    # --- Desync
    c.post("/api/move", json={"dir": "right"})        # pivot to face East
    wait_for(b, lambda s: s["heading"] == 1 and s["state_name"] == "READY")
    c.post("/api/mock/slip")
    c.post("/api/move", json={"dir": "up"})           # col+1 virtually, camera slips
    check("desync detected", wait_for(b, lambda s: s["state_name"] == "DESYNC_PAUSE", 5.0))
    check("desync recovers to READY", wait_for(b, lambda s: s["state_name"] == "READY" and s["vision"] == "SYNCED", 4.0))

    # --- Marker lost / recovered
    c.post("/api/mock/marker", json={"visible": False})
    check("marker lost", wait_for(b, lambda s: s["state_name"] == "MARKER_LOST", 3.0))
    c.post("/api/mock/marker", json={"visible": True})
    check("marker recovered", wait_for(b, lambda s: s["state_name"] == "READY", 3.0))

    # --- Win
    c.post("/api/mock/win")
    check("win message", wait_for(b, lambda s: s["phase"] == "won" and s["message"] == MSG_WIN, 5.0))

    # --- Reset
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
