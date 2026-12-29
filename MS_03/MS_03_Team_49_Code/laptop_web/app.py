"""
Flask web server for the Logic Grid Car (Member 1).

    python laptop_web/app.py --mock                 # no hardware needed
    python laptop_web/app.py --port COM5            # real Pico over USB-serial
    python laptop_web/app.py --port COM5 --no-vision

Browser: http://127.0.0.1:5000
"""

from __future__ import annotations

import argparse
import json
import os
import queue
import sys
import time

_CODE_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if _CODE_DIR not in sys.path:
    sys.path.insert(0, _CODE_DIR)

from flask import Flask, Response, jsonify, request  # noqa: E402

from laptop_web.serial_bridge import BaseBridge, build_bridge  # noqa: E402

_HERE = os.path.dirname(os.path.abspath(__file__))


def _json_body() -> dict:
    data = request.get_json(silent=True)
    return data if isinstance(data, dict) else {}


def _err(message: str, status: int = 400):
    return jsonify({"ok": False, "error": message}), status


def create_app(bridge: BaseBridge) -> Flask:
    app = Flask(__name__,
                template_folder=os.path.join(_HERE, "templates"),
                static_folder=os.path.join(_HERE, "static"))

    @app.get("/")
    def index():
        with open(os.path.join(_HERE, "templates", "index.html"),
                  encoding="utf-8") as f:
            return Response(f.read(), mimetype="text/html")

    @app.get("/camera")
    def camera_page():
        with open(os.path.join(_HERE, "templates", "camera.html"),
                  encoding="utf-8") as f:
            return Response(f.read(), mimetype="text/html")

    @app.get("/video_feed")
    def video_feed():
        get_jpeg = getattr(bridge.tracker, "get_preview_jpeg", None)
        if get_jpeg is None:
            return Response("Camera vision is not active.", status=503,
                            mimetype="text/plain")

        def gen():
            try:
                while getattr(bridge, "_running", True):
                    jpg = get_jpeg()
                    if jpg:
                        yield (b"--frame\r\n"
                               b"Content-Type: image/jpeg\r\n\r\n"
                               + jpg + b"\r\n")
                    time.sleep(0.10)
            except GeneratorExit:
                pass

        return Response(gen(),
                        mimetype="multipart/x-mixed-replace; boundary=frame",
                        headers={"Cache-Control": "no-cache",
                                 "X-Accel-Buffering": "no"})

    @app.get("/api/state")
    def api_state():
        return jsonify(bridge.snapshot())

    @app.get("/api/log")
    def api_log():
        return jsonify(bridge.log_lines())

    @app.get("/api/stream")
    def api_stream():
        q = bridge.subscribe()

        def gen():
            try:
                yield "retry: 1000\n\n"
                yield f"data: {json.dumps(bridge.snapshot())}\n\n"
                while True:
                    try:
                        q.get(timeout=15)
                        while True:          # collapse bursts into one update
                            q.get_nowait()
                    except queue.Empty:
                        pass
                    else:
                        pass
                    yield f"data: {json.dumps(bridge.snapshot())}\n\n"
            finally:
                bridge.unsubscribe(q)

        return Response(gen(), mimetype="text/event-stream",
                        headers={"Cache-Control": "no-cache",
                                 "X-Accel-Buffering": "no"})

    @app.post("/api/key")
    def api_key():
        code = _json_body().get("code")
        if not (isinstance(code, str) and len(code) == 4 and code.isascii()
                and code.isdigit()):
            return _err("code must be exactly 4 digits")
        if not bridge.submit_key(code):
            return _err("Pico not connected", 503)
        return jsonify({"ok": True})

    @app.post("/api/move")
    def api_move():
        direction = _json_body().get("dir")
        if direction not in ("up", "down", "left", "right",
                             "slight_left", "slight_right"):
            return _err("dir must be up, down, left, right, slight_left or slight_right")
        if not bridge.submit_move(direction):
            return _err("Pico not connected", 503)
        return jsonify({"ok": True})

    @app.post("/api/orb")
    def api_orb():
        body = _json_body()
        on = body.get("on")
        if not isinstance(on, bool):
            return _err("on must be a boolean (true or false)", 400)
        if not bridge.submit_orb(on):
            return _err("Pico not connected", 503)
        return jsonify({"ok": True, "on": on})

    @app.post("/api/reset")
    def api_reset():
        bridge.submit_reset()
        return jsonify({"ok": True})

    @app.post("/api/auto_reset")
    def api_auto_reset():
        ok, reason = bridge.submit_auto_reset()
        if not ok:
            if reason == "not_at_end":
                return _err("Auto-reset is only available after pressing the limit switch", 400)
            return _err("Pico not connected", 503)
        return jsonify({"ok": True})

    @app.post("/api/trim")
    def api_trim():
        body = _json_body()
        left = body.get("left")
        right = body.get("right")
        piv_l = body.get("pivot_left_ms")
        piv_r = body.get("pivot_right_ms")
        if not (isinstance(left, int) and isinstance(right, int)
                and 0 <= left <= 255 and 0 <= right <= 255):
            return _err("left and right must be integers in 0..255", 400)
        for name, val in (("pivot_left_ms", piv_l), ("pivot_right_ms", piv_r)):
            if val is not None and not (isinstance(val, int) and 150 <= val <= 3000):
                return _err(f"{name} must be an integer in 150..3000", 400)
        if not bridge.submit_trim(left, right, pivot_left_ms=piv_l, pivot_right_ms=piv_r):
            return _err("Pico not connected", 503)
        return jsonify({"ok": True, "left": left, "right": right,
                        "pivot_left_ms": piv_l, "pivot_right_ms": piv_r})

    # ---- mock-only helpers (404 on real hardware) ----
    def _mock_only():
        return getattr(bridge, "pico", None) if bridge.mode == "mock" else None

    @app.post("/api/mock/orb")
    def mock_orb():
        pico = _mock_only()
        if pico is None:
            return _err("not available", 404)
        pico.set_orb(bool(_json_body().get("on", True)))
        return jsonify({"ok": True})

    @app.post("/api/mock/slip")
    def mock_slip():
        pico = _mock_only()
        if pico is None:
            return _err("not available", 404)
        pico.force_slip()
        return jsonify({"ok": True})

    @app.post("/api/mock/marker")
    def mock_marker():
        pico = _mock_only()
        if pico is None:
            return _err("not available", 404)
        pico.set_marker_visible(bool(_json_body().get("visible", True)))
        return jsonify({"ok": True})

    @app.post("/api/mock/win")
    def mock_win():
        pico = _mock_only()
        if pico is None:
            return _err("not available", 404)
        pico.trigger_win()
        return jsonify({"ok": True})

    return app


def main() -> None:
    ap = argparse.ArgumentParser(description="Logic Grid Car web UI")
    ap.add_argument("--mock", action="store_true", help="simulated Pico + camera")
    ap.add_argument("--host", default=None,
                    help="Pico 2 W Wi-Fi IP address (uses TCP instead of USB serial)")
    ap.add_argument("--tcp-port", type=int, default=4242,
                    help="Pico 2 W TCP port (default 4242)")
    ap.add_argument("--port", default="COM5", help="Pico USB serial port (if --host not set)")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--no-vision", action="store_true",
                    help="do not use the camera tracker (fallback tracker)")
    ap.add_argument("--camera", type=int, default=0,
                    help="webcam index (0=laptop built-in, 1=external USB cam)")
    ap.add_argument("--http-port", type=int, default=5000)
    args = ap.parse_args()

    bridge = build_bridge(args.mock, args.port, args.baud, args.no_vision,
                          camera_index=args.camera,
                          host=args.host, tcp_port=args.tcp_port)
    bridge.start()
    app = create_app(bridge)
    target = "MOCK" if args.mock else (f"wifi://{args.host}:{args.tcp_port}" if args.host else args.port)
    print(f"[web] http://127.0.0.1:{args.http_port}  "
          f"({target}, vision={bridge.vision_source})")
    try:
        app.run(host="127.0.0.1", port=args.http_port, threaded=True,
                use_reloader=False)
    finally:
        bridge.stop()


if __name__ == "__main__":
    main()
