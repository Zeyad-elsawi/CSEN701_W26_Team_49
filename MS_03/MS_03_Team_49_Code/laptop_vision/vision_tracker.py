"""
CONTRACT B — AI Vision <-> Web Server Interface (Member 2 <-> Member 1)

Owner: Member 2 (AI Vision Script — OpenCV + ArUco + A3 Homography)
Consumer: Member 1 (Flask Web Server + Serial Bridge in laptop_web/)

Pipeline:
  1. Load homography from laptop_vision/calibration.json (written by
     calibrate.py) mapping camera pixels -> maze (row, col). If the 4
     corner markers (IDs 1-4) are visible, the homography is recomputed
     live every frame so a nudged camera self-corrects.
  2. Detect the car's roof ArUco marker (DICT_4X4_50, ID 0) in a
     background capture thread.
  3. Frame debouncing (3 frames to acquire, 5 to change cell), an
     out-of-bounds reject and a 0.5 s marker-lost timeout keep
     get_latest_state() clean and thread-safe.

Standalone usage:
  python vision_tracker.py --debug      # live annotated window (q quits)
  python vision_tracker.py --selftest   # synthetic pass/fail, no hardware
  python vision_tracker.py --camera 1 --debug

Contract B (frozen — do not change signatures):
  tracker.start() / tracker.stop() / tracker.get_latest_state()
  get_latest_state() -> {visible, row, col, heading_deg, timestamp}
"""

from __future__ import annotations

import argparse
import math
import os
import sys
import threading
import time
from typing import Optional, TypedDict

import cv2
import numpy as np

_HERE = os.path.dirname(os.path.abspath(__file__))
if _HERE not in sys.path:
    sys.path.insert(0, _HERE)

import calibrate as _cal  # noqa: E402

ACQUIRE_FRAMES = 3       # consistent frames before the first cell is reported
CHANGE_FRAMES = 5        # consistent frames before the reported cell changes
LOST_TIMEOUT_S = 0.5     # no detection for this long -> visible = False
HEADING_HYSTERESIS_DEG = 45.0  # strict 90-deg cardinal quadrant snap (0, 90, 180, 270)
CAR_HEADING_OFFSET_DEG = 0.0   # add 90/180/270 if ArUco ID 0 is taped rotated on roof
_HEADING_CARDINAL = {0: "N", 90: "E", 180: "S", 270: "W"}
CAMERA_SCAN = 4          # try camera_index .. camera_index+3
REOPEN_AFTER_FAILURES = 40  # consecutive failed reads (~2 s) before reopening


class VisionState(TypedDict):
    # Coordinate convention: (row=0, col=0) is TOP-LEFT of overhead warped maze;
    # row increases downward (0..maze_rows-1), col increases rightward (0..maze_cols-1).
    visible: bool                 # True if car ArUco marker is currently tracked
    row: Optional[int]            # 0 .. maze_rows - 1, or None if not visible
    col: Optional[int]            # 0 .. maze_cols - 1, or None if not visible
    heading_deg: Optional[float]  # 0=North(up), 90=East(right), 180=South, 270=West
    timestamp: float              # time.monotonic() of last update


class VisionTracker:
    """Thread-safe overhead ArUco tracker (Contract B, Member 2)."""

    def __init__(
        self,
        camera_index: int = 0,
        maze_rows: int = 2,
        maze_cols: int = 4,
        car_marker_id: int = 0,
    ) -> None:
        self.camera_index = camera_index
        self.maze_rows = maze_rows
        self.maze_cols = maze_cols
        self.car_marker_id = car_marker_id
        try:
            layout = _cal.read_maze_layout()
            self._start_cell = (layout["start"][0], layout["start"][1])
            self._end_cell = (layout["end"][0], layout["end"][1])
            self._walls = list(layout["walls"])
        except Exception:
            self._start_cell = (maze_rows - 1, 0)
            self._end_cell = (0, maze_cols - 1)
            self._walls = []
        self._state: VisionState = {
            "visible": False,
            "row": None,
            "col": None,
            "heading_deg": None,
            "raw_heading_deg": None,  # type: ignore[typeddict-unknown-key]
            "timestamp": time.monotonic(),
        }
        self._lock = threading.Lock()
        self._running = False
        self._thread: Optional[threading.Thread] = None
        self._cap = None
        self._dictionary = None
        self._detector = None
        self._H: Optional[np.ndarray] = None
        self._cal: Optional[dict] = None
        self._cand: Optional[tuple] = None
        self._cand_count = 0
        self._cell: Optional[tuple] = None
        self._heading_snap: Optional[float] = None
        self._last_detect_ts = 0.0
        self._last_det = (None, None)
        self._read_failures = 0
        self._cam_idx: Optional[int] = None
        self._debug = False
        self._preview_lock = threading.Lock()
        self._preview_frame = None
        self._preview_H: Optional[np.ndarray] = None
        self._preview_det = (None, None)
        self._preview_live_cal = False
        self._preview_jpg: Optional[bytes] = None
        self._preview_jpg_ts = 0.0

    # ------------------------------------------------------------ Contract B
    def start(self) -> None:
        """Open the overhead webcam and start the background detection thread."""
        if self._running:
            return
        self._prepare()
        self._running = True
        self._thread = threading.Thread(target=self._loop,
                                        name="vision-tracker", daemon=True)
        self._thread.start()

    def stop(self) -> None:
        """Stop the background detection thread and release the webcam."""
        self._running = False
        if self._thread is not None:
            self._thread.join(timeout=2.0)
            self._thread = None
        self._release_camera()
        try:
            cv2.destroyAllWindows()
        except cv2.error:  # opencv-python-headless has no GUI backend
            pass

    def get_latest_state(self) -> VisionState:
        """Return a thread-safe copy of the latest debounced car cell & visibility."""
        with self._lock:
            return dict(self._state)  # type: ignore[return-value]

    # ----------------------------------------------------------- setup helpers
    def _prepare(self) -> None:
        self._dictionary, self._detector = _cal._aruco()
        self._load_homography()
        self._open_camera()

    def _load_homography(self) -> None:
        try:
            self._cal = _cal.load_calibration()
            self._H = _cal.homography(self._cal)
            cal_rows = int(self._cal.get("maze_rows", self.maze_rows))
            cal_cols = int(self._cal.get("maze_cols", self.maze_cols))
            if (cal_rows, cal_cols) != (self.maze_rows, self.maze_cols):
                # The saved H maps to the OLD grid size. Rebuild it from the
                # saved image corner points for the current grid instead.
                rebuilt = None
                pts = self._cal.get("image_points")
                if pts and len(pts) == 4:
                    rebuilt = _cal.homography_from_points(
                        pts, self.maze_rows, self.maze_cols, preserve_order=True)
                if rebuilt is not None:
                    self._H = rebuilt
                    print(f"[vision] calibration.json was made for "
                          f"{cal_rows}x{cal_cols}; rebuilt homography for "
                          f"{self.maze_rows}x{self.maze_cols} (config.h)")
                else:
                    self._H = None
                    print(f"[vision] WARNING: calibration.json is for "
                          f"{cal_rows}x{cal_cols} but config.h says "
                          f"{self.maze_rows}x{self.maze_cols} and cannot be "
                          f"rebuilt — re-run calibrate.py")
            print(f"[vision] homography loaded "
                  f"({self._cal.get('source', '?')}, "
                  f"{self._cal.get('created', '')})")
        except _cal.CalibrationError as exc:
            self._cal = None
            self._H = None
            print(f"[vision] WARNING: {exc}")
            print("[vision] will try the 4 live corner markers instead")

    def _open_camera(self) -> None:
        last_err = "no camera indices tried"
        fallback = None
        for idx in range(self.camera_index, self.camera_index + CAMERA_SCAN):
            cap = _cal.open_camera(idx)
            if cap is None:
                last_err = f"index {idx} not opened"
                continue
            ok, frame = _cal._warm_up(cap)
            if not ok or frame is None:
                cap.release()
                last_err = f"index {idx} opened but read no frame"
                continue
            if float(frame.mean()) <= 2.0 and fallback is None:
                # Likely an idle virtual camera (e.g. Iriun black frame); keep checking
                fallback = (idx, cap, frame)
                continue
            if fallback is not None:
                fallback[1].release()
            self._cap = cap
            self._cam_idx = idx
            size = (frame.shape[1], frame.shape[0])
            print(f"[vision] camera index {idx} opened ({size[0]}x{size[1]})")
            return
        if fallback is not None:
            idx, cap, frame = fallback
            self._cap = cap
            self._cam_idx = idx
            size = (frame.shape[1], frame.shape[0])
            print(f"[vision] camera index {idx} opened ({size[0]}x{size[1]})")
            return
        raise RuntimeError(
            f"no usable webcam found starting at index {self.camera_index} "
            f"({last_err}). Close other apps using the camera or pass --camera N")

    def _release_camera(self) -> None:
        cap, self._cap = self._cap, None
        if cap is not None:
            try:
                cap.release()
            except Exception:
                pass

    # ------------------------------------------------------------ capture loop
    def _loop(self) -> None:
        while self._running:
            self._step()
            time.sleep(0.02)  # yield GIL so Flask web UI stays snappy

    def _step(self) -> None:
        """Read and process one frame; handle a dead camera safely."""
        cap = self._cap
        if cap is None:
            self._on_no_frame()
            time.sleep(0.1)
            return
        ok, frame = cap.read()
        if not ok or frame is None:
            self._on_no_frame()
            time.sleep(0.05)
            return
        self._read_failures = 0
        try:
            self._process_frame(frame)
        except Exception as exc:  # never kill the thread on one bad frame
            print(f"[vision] frame error: {exc}")
            time.sleep(0.1)

    def _on_no_frame(self) -> None:
        """Camera gave no frame: still expire the state (no stale visible=True)
        and try to reopen the camera after a run of failures."""
        now = time.monotonic()
        with self._lock:
            self._expire_if_lost(now)
            self._state["timestamp"] = now
        self._read_failures += 1
        if self._read_failures >= REOPEN_AFTER_FAILURES:
            self._read_failures = 0
            print("[vision] camera stopped delivering frames — reopening")
            self._release_camera()
            try:
                self._open_camera()
            except RuntimeError as exc:
                print(f"[vision] reopen failed: {exc}")

    def _expire_if_lost(self, now: float) -> None:
        """Caller holds self._lock. Drop to visible=False after the timeout."""
        if self._state["visible"] and \
                (now - self._last_detect_ts) > LOST_TIMEOUT_S:
            self._state.update(visible=False, row=None, col=None,
                               heading_deg=None, raw_heading_deg=None)  # type: ignore[call-arg]
            self._cand = None
            self._cand_count = 0
            self._cell = None
            self._heading_snap = None

    def _process_frame(self, frame) -> None:
        now = time.monotonic()
        corners, ids, _ = self._detector.detectMarkers(frame)  # once per frame
        self._last_det = (corners, ids)
        live_H = self._live_homography(corners, ids)
        if live_H is not None:
            self._H = live_H  # auto-calibrated live from 4 corners; keep as fallback if a corner is later occluded
            H = live_H
        else:
            H = self._H
        raw = self._detect_car(corners, ids, H) if H is not None else None

        with self._lock:
            if raw is not None:
                row, col, heading = raw
                self._last_detect_ts = now
                if self._cand == (row, col):
                    self._cand_count += 1
                else:
                    self._cand = (row, col)
                    self._cand_count = 1
                required = (ACQUIRE_FRAMES if self._cell is None
                            else CHANGE_FRAMES)
                if self._cand_count >= required:
                    self._cell = (row, col)
                    self._heading_snap = self._snap_heading(
                        heading, self._heading_snap)
                if self._cell is not None:
                    self._state["visible"] = True
                    self._state["row"], self._state["col"] = self._cell
                    self._state["heading_deg"] = self._heading_snap
                    self._state["raw_heading_deg"] = round(float(heading), 1)  # type: ignore[typeddict-unknown-key]
            else:
                self._expire_if_lost(now)
            self._state["timestamp"] = now

        with self._preview_lock:
            self._preview_frame = frame.copy()
            self._preview_H = H.copy() if H is not None else None
            self._preview_det = (corners, ids)
            self._preview_live_cal = live_H is not None

        if self._debug:
            self._show_debug(frame, H)

    def _live_homography(self, corners, ids) -> Optional[np.ndarray]:
        found = _cal.corner_markers_from_detection(corners, ids)
        if found is None:
            return None
        # Preserve exact physical board corner IDs: TL=4, TR=3, BR=1, BL=2
        points = [found[mid] for mid in _cal.CORNER_IDS]
        return _cal.homography_from_points(points, self.maze_rows,
                                           self.maze_cols, preserve_order=True)

    def _detect_car(self, corners, ids, H):
        if ids is None:
            return None
        best = None
        for i, mid in enumerate(ids.flatten()):
            if int(mid) != self.car_marker_id:
                continue
            pts = corners[i].reshape(4, 2).astype(np.float64)
            center = pts.mean(axis=0)
            cell = _cal.compute_cell(H, center[0], center[1],
                                     self.maze_rows, self.maze_cols)
            if cell is None:
                continue  # out of the warped grid -> treat as not visible
            heading = self._marker_heading(pts, H)
            best = (cell[0], cell[1], heading)
        return best

    def _marker_heading(self, pts: np.ndarray, H) -> float:
        warped = cv2.perspectiveTransform(
            pts.reshape(1, 4, 2).astype(np.float64), H).reshape(4, 2)
        tl, tr, br, bl = warped
        fwd = (tl + tr) / 2.0 - (bl + br) / 2.0
        if np.linalg.norm(fwd) < 1e-9:
            return 0.0
        return (math.degrees(math.atan2(fwd[0], -fwd[1])) + CAR_HEADING_OFFSET_DEG) % 360.0

    @staticmethod
    def _snap_heading(raw: float,
                      current: Optional[float]) -> float:
        nearest = round(raw / 90.0) * 90.0 % 360.0
        if current is None:
            return nearest
        dist_to_current = abs((raw - current + 180.0) % 360.0 - 180.0)
        if dist_to_current <= HEADING_HYSTERESIS_DEG:
            return current
        return nearest

    # --------------------------------------------------------------- debug UI
    def run_debug(self) -> int:
        """Interactive window on the main thread (q / ESC quits)."""
        try:
            self._prepare()
        except Exception as exc:
            print(f"ERROR: {exc}", file=sys.stderr)
            return 1
        self._running = True
        self._debug = True
        print("tracking — press q or ESC in the video window to stop")
        while self._running:
            self._step()
        self.stop()
        return 0

    def _show_debug(self, frame, H) -> None:
        annotated = self._annotated(frame.copy(), H)
        cv2.imshow("vision_tracker --debug (q quits)", annotated)
        key = cv2.waitKey(1) & 0xFF
        if key in (ord("q"), 27):
            self._running = False

    def get_preview_jpeg(self, quality: int = 65) -> Optional[bytes]:
        """Return the latest OpenCV annotated frame encoded as JPEG (thread-safe, cached ~12 FPS)."""
        now = time.monotonic()
        with self._preview_lock:
            if self._preview_jpg is not None and (now - self._preview_jpg_ts) < 0.08:
                return self._preview_jpg
            if self._preview_frame is None:
                return None
            frame = self._preview_frame.copy()
            H = self._preview_H.copy() if self._preview_H is not None else None
            det = self._preview_det
            live_cal = self._preview_live_cal
        vis = self._annotated(frame, H, det=det, live_cal=live_cal)
        if vis.shape[1] > 640:
            scale = 640.0 / vis.shape[1]
            vis = cv2.resize(vis, (640, int(round(vis.shape[0] * scale))),
                             interpolation=cv2.INTER_AREA)
        ok, buf = cv2.imencode(".jpg", vis, [int(cv2.IMWRITE_JPEG_QUALITY), quality])
        if not ok:
            return None
        jpg = buf.tobytes()
        with self._preview_lock:
            self._preview_jpg = jpg
            self._preview_jpg_ts = now
        return jpg

    def _annotated(self, vis, H, det=None, live_cal: Optional[bool] = None):
        if vis.ndim == 2:
            vis = cv2.cvtColor(vis, cv2.COLOR_GRAY2BGR)
        with self._lock:
            st = dict(self._state)
        if H is not None:
            try:
                H_inv = np.linalg.inv(H)
            except np.linalg.LinAlgError:
                H_inv = None
            if H_inv is not None:
                cell_px = _cal.CELL_PX
                w = self.maze_cols * cell_px
                h = self.maze_rows * cell_px
                # Highlight the currently tracked car cell in translucent green
                if st["visible"] and st["row"] is not None and st["col"] is not None:
                    r0, c0 = int(st["row"]), int(st["col"])
                    quad = np.float32([
                        [c0 * cell_px, r0 * cell_px],
                        [(c0 + 1) * cell_px, r0 * cell_px],
                        [(c0 + 1) * cell_px, (r0 + 1) * cell_px],
                        [c0 * cell_px, (r0 + 1) * cell_px],
                    ]).reshape(-1, 1, 2)
                    img_quad = cv2.perspectiveTransform(quad, H_inv).astype(np.int32)
                    overlay = vis.copy()
                    cv2.fillPoly(overlay, [img_quad], (0, 210, 120))
                    cv2.addWeighted(overlay, 0.28, vis, 0.72, 0, vis)
                # Draw warped grid lines
                for c in range(self.maze_cols + 1):
                    self._warp_line_inv(H_inv, (c * cell_px, 0),
                                        (c * cell_px, h), vis)
                for r in range(self.maze_rows + 1):
                    self._warp_line_inv(H_inv, (0, r * cell_px),
                                        (w, r * cell_px), vis)
                # Draw hardcoded physical foam walls in thick red
                for (r1, c1), (r2, c2) in self._walls:
                    if r1 == r2 and abs(c1 - c2) == 1:
                        x = max(c1, c2) * cell_px
                        self._warp_line_inv(H_inv, (x, r1 * cell_px),
                                            (x, (r1 + 1) * cell_px), vis,
                                            color=(0, 45, 255), thickness=6)
                    elif c1 == c2 and abs(r1 - r2) == 1:
                        y = max(r1, r2) * cell_px
                        self._warp_line_inv(H_inv, (c1 * cell_px, y),
                                            ((c1 + 1) * cell_px, y), vis,
                                            color=(0, 45, 255), thickness=6)
                # Label every grid cell (r,c) + START / FINISH
                for r in range(self.maze_rows):
                    for c in range(self.maze_cols):
                        cx = (c + 0.5) * cell_px
                        cy = (r + 0.5) * cell_px
                        pt = cv2.perspectiveTransform(
                            np.float32([[[cx, cy]]]), H_inv)[0][0]
                        label = f"r{r}c{c}"
                        if (r, c) == self._start_cell:
                            label += " START"
                        elif (r, c) == self._end_cell:
                            label += " END"
                        tx, ty = int(pt[0]) - 22, int(pt[1]) + 5
                        cv2.putText(vis, label, (tx, ty),
                                    cv2.FONT_HERSHEY_SIMPLEX, 0.45,
                                    (0, 0, 0), 3, cv2.LINE_AA)
                        cv2.putText(vis, label, (tx, ty),
                                    cv2.FONT_HERSHEY_SIMPLEX, 0.45,
                                    (190, 210, 0), 1, cv2.LINE_AA)
        corners, ids = det if det is not None else self._last_det
        detected_ids: list[int] = []
        if ids is not None:
            cv2.aruco.drawDetectedMarkers(vis, corners, ids)
            for i, mid in enumerate(ids.flatten()):
                mid_i = int(mid)
                detected_ids.append(mid_i)
                if mid_i == self.car_marker_id:
                    pts = corners[i].reshape(4, 2).astype(np.float32)
                    center = pts.mean(axis=0)
                    front = (pts[0] + pts[1]) / 2.0
                    cv2.polylines(vis, [pts.astype(np.int32)], True,
                                  (0, 255, 0), 3, cv2.LINE_AA)
                    cv2.arrowedLine(
                        vis,
                        (int(center[0]), int(center[1])),
                        (int(front[0]), int(front[1])),
                        (0, 255, 0), 3, tipLength=0.35,
                    )
        # Top HUD bar
        hud = vis.copy()
        cv2.rectangle(hud, (0, 0), (vis.shape[1], 56), (12, 14, 16), -1)
        cv2.addWeighted(hud, 0.72, vis, 0.28, 0, vis)
        if st["visible"] and st["row"] is not None:
            hdeg = st["heading_deg"] if st["heading_deg"] is not None else 0.0
            card = _HEADING_CARDINAL.get(int(round(hdeg / 90.0) * 90) % 360, "?")
            text = (f"CAR: cell r{st['row']} c{st['col']}  "
                    f"head {hdeg:.0f} deg ({card})")
            color = (0, 230, 120)
        else:
            text = "CAR: NOT VISIBLE (need marker ID 0 inside grid)"
            color = (60, 80, 255)
        cv2.putText(vis, text, (10, 24), cv2.FONT_HERSHEY_SIMPLEX,
                    0.62, color, 2, cv2.LINE_AA)
        cal_txt = ("CALIB: LIVE 4-CORNERS" if live_cal
                   else ("CALIB: SAVED" if H is not None else "NO CALIBRATION"))
        cal_col = ((190, 210, 0) if live_cal
                   else ((0, 200, 255) if H is not None else (60, 80, 255)))
        id_txt = "IDs: " + (", ".join(str(x) for x in sorted(set(detected_ids)))
                            if detected_ids else "none")
        cv2.putText(vis, f"{cal_txt}   |   {id_txt}", (10, 47),
                    cv2.FONT_HERSHEY_SIMPLEX, 0.50, cal_col, 1, cv2.LINE_AA)
        return vis

    @staticmethod
    def _warp_line_inv(H_inv, p0, p1, vis,
                       color=(190, 210, 0), thickness: int = 2) -> None:
        pts = np.float32([p0, p1]).reshape(-1, 1, 2)
        img_pts = cv2.perspectiveTransform(pts, H_inv)
        a = tuple(int(v) for v in img_pts[0][0])
        b = tuple(int(v) for v in img_pts[1][0])
        cv2.line(vis, a, b, color, thickness, cv2.LINE_AA)

    @staticmethod
    def _warp_line(H, p0, p1, vis) -> None:
        try:
            H_inv = np.linalg.inv(H)
        except np.linalg.LinAlgError:
            return
        VisionTracker._warp_line_inv(H_inv, p0, p1, vis)

    # ------------------------------------------------------------- self-test
    def run_selftest(self) -> int:
        """Synthetic frames, no hardware. Returns process exit code."""
        print("vision_tracker --selftest (synthetic, no camera needed)")
        failures = [0]
        rows, cols = self.maze_rows, self.maze_cols
        w, h = cols * _cal.CELL_PX, rows * _cal.CELL_PX
        scale, off = 2, 60
        frame_w = w * scale + 2 * off
        frame_h = h * scale + 2 * off
        H = np.float32([[1.0 / scale, 0, -off / scale],
                        [0, 1.0 / scale, -off / scale],
                        [0, 0, 1]])
        self._dictionary, self._detector = _cal._aruco()
        self._H = H
        self._cal = {"maze_rows": rows, "maze_cols": cols,
                     "cell_px": _cal.CELL_PX}

        real_mono = time.monotonic
        time_offset = [0.0]

        def fake_mono():
            return real_mono() + time_offset[0]

        def force_time(t: float) -> None:
            time_offset[0] = t - real_mono()

        def reset() -> None:
            with self._lock:
                self._state.update(visible=False, row=None, col=None,
                                   heading_deg=None, timestamp=0.0)
                self._cand = None
                self._cand_count = 0
                self._cell = None
                self._heading_snap = None
                self._last_detect_ts = 0.0

        def scene(cell=None, car_visible=True, car_offset=(0, 0),
                  rotate_deg=0, with_corners=True):
            img = np.full((frame_h, frame_w), 255, np.uint8)

            def to_cam(p):
                return (p[0] * scale + off, p[1] * scale + off)

            def paste(marker_id, center, px, rot):
                m = cv2.aruco.generateImageMarker(self._dictionary,
                                                  marker_id, px)
                if rot:
                    m = _rotate_image(m, rot)
                x = int(center[0] - m.shape[1] // 2)
                y = int(center[1] - m.shape[0] // 2)
                if x < 0 or y < 0 or \
                        y + m.shape[0] > img.shape[0] or \
                        x + m.shape[1] > img.shape[1]:
                    return
                img[y:y + m.shape[0], x:x + m.shape[1]] = m

            if with_corners:
                for mid, mp in zip(_cal.CORNER_IDS,
                                   [(0, 0), (w, 0), (w, h), (0, h)]):
                    paste(mid, to_cam(mp), 90, 0)
            if car_visible and cell is not None:
                r, c = cell
                mc = (c * _cal.CELL_PX + _cal.CELL_PX // 2 + car_offset[0],
                      r * _cal.CELL_PX + _cal.CELL_PX // 2 + car_offset[1])
                paste(self.car_marker_id, to_cam(mc), 110, rotate_deg)
            return img

        def feed(img, n, t0=None):
            for i in range(n):
                if t0 is not None:
                    force_time(t0 + i * 0.03)
                self._process_frame(img)

        def state():
            return self.get_latest_state()

        def check(name, cond, detail=""):
            if cond:
                print(f"  PASS  {name}")
            else:
                failures[0] += 1
                print(f"  FAIL  {name}  {detail}")

        time.monotonic = fake_mono
        try:
            print("[1] acquire every cell")
            for r in range(rows):
                for c in range(cols):
                    reset()
                    force_time(100.0)
                    feed(scene((r, c)), ACQUIRE_FRAMES + 1)
                    st = state()
                    check(f"cell ({r},{c})",
                          st["visible"] and st["row"] == r and st["col"] == c,
                          f"got visible={st['visible']} "
                          f"row={st['row']} col={st['col']}")

            print("[2] debounce: stray frames must NOT change the cell")
            reset()
            force_time(200.0)
            target_r, target_c = rows - 1, cols - 1
            feed(scene((0, 0)), ACQUIRE_FRAMES + 1)
            feed(scene((target_r, target_c)), CHANGE_FRAMES - 1)
            st = state()
            check("stays (0,0) after 4 stray frames",
                  st["row"] == 0 and st["col"] == 0,
                  f"got row={st['row']} col={st['col']}")
            feed(scene((target_r, target_c)), 1)
            st = state()
            check("changes after 5 consistent frames",
                  st["row"] == target_r and st["col"] == target_c,
                  f"got row={st['row']} col={st['col']}")

            print("[3] out-of-bounds marker is rejected (-> lost)")
            reset()
            force_time(300.0)
            feed(scene((0, 0)), ACQUIRE_FRAMES + 1)
            feed(scene((0, 0), car_offset=(-52, 0)), 3, t0=300.6)
            st = state()
            check("oob marker treated as not visible",
                  not st["visible"] and st["row"] is None,
                  f"got visible={st['visible']} row={st['row']}")

            print("[4] marker lost -> False after 0.5 s, then recovery")
            reset()
            force_time(400.0)
            feed(scene((1, 1)), ACQUIRE_FRAMES + 1)
            check("visible while marker present", state()["visible"])
            feed(scene((1, 1), car_visible=False), 2, t0=400.7)
            st = state()
            check("visible False after 0.5 s occlusion",
                  not st["visible"] and st["row"] is None
                  and st["col"] is None,
                  f"got {st}")
            feed(scene((1, 1)), ACQUIRE_FRAMES + 1, t0=401.0)
            st = state()
            check("recovers after re-acquire",
                  st["visible"] and st["row"] == 1 and st["col"] == 1,
                  f"got {st}")

            print("[5] heading snap to cardinals")
            reset()
            force_time(500.0)
            feed(scene((0, 0), rotate_deg=0), ACQUIRE_FRAMES + 1)
            h0 = state()["heading_deg"]
            check("upright marker -> ~0 deg",
                  h0 is not None and min(abs(h0), abs(h0 - 360)) <= 25,
                  f"got {h0}")
            reset()
            force_time(600.0)
            feed(scene((0, 0), rotate_deg=90), ACQUIRE_FRAMES + 1)
            h90 = state()["heading_deg"]
            check("marker rotated 90 deg -> ~90 deg",
                  h90 is not None and abs(h90 - 90) <= 25,
                  f"got {h90}")

            print("[6] corner markers missing -> stored H still works")
            reset()
            force_time(700.0)
            t6_r, t6_c = min(1, rows - 1), cols - 1
            feed(scene((t6_r, t6_c), with_corners=False), ACQUIRE_FRAMES + 1)
            st = state()
            check(f"cell ({t6_r},{t6_c}) from calibration.json only",
                  st["visible"] and st["row"] == t6_r and st["col"] == t6_c,
                  f"got {st}")

            print("[7] camera stops delivering frames -> must not stay visible")
            reset()
            force_time(800.0)
            feed(scene((0, 1)), ACQUIRE_FRAMES + 1)
            check("visible before camera failure", state()["visible"])
            real_reopen = self._open_camera
            self._open_camera = lambda: None  # no real camera in selftest
            self._release_camera = lambda: None
            try:
                force_time(800.2)
                self._on_no_frame()
                check("still visible inside the 0.5 s window",
                      state()["visible"])
                force_time(801.0)
                self._on_no_frame()
                st = state()
                check("visible False after 0.5 s without frames",
                      not st["visible"] and st["row"] is None, f"got {st}")
            finally:
                self._open_camera = real_reopen
                del self._release_camera

            print("[8] calibration for a different grid size is rebuilt")
            saved = (self._H, self.maze_rows, self.maze_cols, self._cal)
            pts = [[0, 0], [w, 0], [w, h], [0, h]]
            real_load = _cal.load_calibration
            _cal.load_calibration = lambda *a, **k: {
                "H": np.eye(3).tolist(), "maze_rows": rows + 1,
                "maze_cols": cols, "cell_px": _cal.CELL_PX,
                "image_points": pts, "source": "selftest"}
            try:
                self._load_homography()
                cell = _cal.compute_cell(self._H, w - 1, h - 1, rows, cols) \
                    if self._H is not None else None
                check("H rebuilt for current grid (corner -> last cell)",
                      cell == (rows - 1, cols - 1), f"got {cell}")
            finally:
                _cal.load_calibration = real_load
                self._H, self.maze_rows, self.maze_cols, self._cal = saved
        finally:
            time.monotonic = real_mono

        n = failures[0]
        print(f"\n{'ALL TESTS PASSED' if n == 0 else f'{n} TEST(S) FAILED'}")
        return 0 if n == 0 else 1


def _rotate_image(img, deg: int):
    deg %= 360
    if deg == 0:
        return img
    if deg == 90:
        return cv2.rotate(img, cv2.ROTATE_90_CLOCKWISE)
    if deg == 180:
        return cv2.rotate(img, cv2.ROTATE_180)
    if deg == 270:
        return cv2.rotate(img, cv2.ROTATE_90_COUNTERCLOCKWISE)
    return img


def main() -> int:
    ap = argparse.ArgumentParser(description="ArUco car tracker (Contract B)")
    ap.add_argument("--camera", type=int, default=0)
    ap.add_argument("--rows", type=int, default=None,
                    help="override maze rows (default: from app/config.h)")
    ap.add_argument("--cols", type=int, default=None,
                    help="override maze cols (default: from app/config.h)")
    ap.add_argument("--debug", action="store_true",
                    help="live annotated window (q or ESC quits)")
    ap.add_argument("--selftest", action="store_true",
                    help="run synthetic tests and exit")
    args = ap.parse_args()

    rows, cols = args.rows, args.cols
    if rows is None or cols is None:
        try:
            cfg_rows, cfg_cols = _cal.read_maze_config()
            rows = rows if rows is not None else cfg_rows
            cols = cols if cols is not None else cfg_cols
        except _cal.CalibrationError:
            rows = rows or 2
            cols = cols or 4

    tracker = VisionTracker(camera_index=args.camera, maze_rows=rows,
                            maze_cols=cols)
    if args.selftest:
        return tracker.run_selftest()
    if args.debug:
        return tracker.run_debug()

    try:
        tracker.start()
    except Exception as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
    print("tracking in background — Ctrl+C to stop")
    try:
        while tracker._running:
            time.sleep(0.5)
            st = tracker.get_latest_state()
            if st["visible"]:
                print(f"\r  visible  cell=({st['row']},{st['col']})  "
                      f"heading={st['heading_deg']:.0f}   ",
                      end="", flush=True)
            else:
                print("\r  car NOT VISIBLE                    ",
                      end="", flush=True)
    except KeyboardInterrupt:
        print()
    finally:
        tracker.stop()
    return 0


if __name__ == "__main__":
    sys.exit(main())
