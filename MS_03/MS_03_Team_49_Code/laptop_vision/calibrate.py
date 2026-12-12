"""
Camera -> maze homography calibration (Member 2, MS_03 AI Vision).

Modes
-----
  --gen-markers   write printable ArUco PNGs (DICT_4X4_50, IDs 0..4)
  --markers       auto-detect the 4 corner markers (default; live camera
                  or a still photo via --image) and save calibration.json
  --click         click the 4 grid corners manually in order
                  TL -> TR -> BR -> BL (right-click undoes, ENTER confirms)

Output
------
  laptop_vision/calibration.json   consumed by vision_tracker.py (Contract B)

Coordinate convention (matches app/config.h & sm_types.h):
  (row=0, col=0) = TOP-LEFT of the overhead warped maze view.
  Maze warp target: W = MAZE_COLS * 100 px, H = MAZE_ROWS * 100 px.

Usage examples
--------------
  python calibrate.py --gen-markers
  python calibrate.py                       # live camera, auto corner detect
  python calibrate.py --camera 1
  python calibrate.py --image photo.jpg     # still photo
  python calibrate.py --click               # manual 4-corner clicks
  python calibrate.py --click --image photo.jpg
"""

from __future__ import annotations

import argparse
import datetime as _dt
import json
import os
import re
import sys
from typing import Dict, List, Optional, Sequence, Tuple

import cv2
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
CODE_DIR = os.path.dirname(HERE)
CONFIG_H = os.path.join(CODE_DIR, "app", "config.h")
DEFAULT_OUT = os.path.join(HERE, "calibration.json")
MARKERS_DIR = os.path.join(HERE, "markers")

DICT_NAME = "DICT_4X4_50"
# Physical foam-board corner mapping in TL -> TR -> BR -> BL order:
#   TL (r0,c0) = ID 4, TR (r0,c1, Reward) = ID 3, BR (r2,c1, Start) = ID 1, BL (r2,c0) = ID 2
CORNER_IDS = (4, 3, 1, 2)
CAR_MARKER_ID = 0
CELL_PX = 100
PRINT_DPI = 300
CORNER_MM = 30
CAR_MM = 40
MIN_QUAD_AREA_PX = 1000.0
STABLE_FRAMES_TO_SAVE = 10

_CORNER_LABELS = ("TL (top-left)", "TR (top-right)",
                  "BR (bottom-right)", "BL (bottom-left)")


class CalibrationError(RuntimeError):
    pass


def _aruco():
    dictionary = cv2.aruco.getPredefinedDictionary(
        getattr(cv2.aruco, DICT_NAME))
    params = cv2.aruco.DetectorParameters()
    params.cornerRefinementMethod = cv2.aruco.CORNER_REFINE_SUBPIX
    params.adaptiveThreshWinSizeMax = 45
    params.minMarkerPerimeterRate = 0.02
    detector = cv2.aruco.ArucoDetector(dictionary, params)
    return dictionary, detector


def read_maze_config(path: str = CONFIG_H) -> Tuple[int, int]:
    try:
        with open(path, "r", encoding="utf-8") as f:
            text = f.read()
    except OSError as exc:
        raise CalibrationError(f"cannot read {path}: {exc}") from exc
    m_rows = re.search(r"#define\s+MAZE_ROWS\s+(\d+)", text)
    m_cols = re.search(r"#define\s+MAZE_COLS\s+(\d+)", text)
    if not (m_rows and m_cols):
        raise CalibrationError(
            f"MAZE_ROWS / MAZE_COLS not found in {path} "
            "(config.h is the single source of truth for the grid)")
    return int(m_rows.group(1)), int(m_cols.group(1))


def read_maze_layout(path: str = CONFIG_H) -> dict:
    """Read grid size, start/end cells, and hardcoded walls from app/config.h."""
    rows, cols = read_maze_config(path)
    with open(path, "r", encoding="utf-8") as f:
        text = f.read()

    def _parse_int(name: str, default: int) -> int:
        m = re.search(rf"#define\s+{name}\s+(\d+)u?", text)
        return int(m.group(1)) if m else default

    start_r = _parse_int("MAZE_START_ROW", rows - 1)
    start_c = _parse_int("MAZE_START_COL", 0)
    start_h = _parse_int("MAZE_START_HEADING", 0)
    end_r = _parse_int("MAZE_END_ROW", 0)
    end_c = _parse_int("MAZE_END_COL", cols - 1)

    walls: List[Tuple[Tuple[int, int], Tuple[int, int]]] = []
    m_walls = re.search(r"#define\s+MAZE_WALLS_INIT\s+\{(.+)\}", text)
    if m_walls:
        for a, b, c, d in re.findall(
            r"\{\s*(\d+)u?\s*,\s*(\d+)u?\s*,\s*(\d+)u?\s*,\s*(\d+)u?\s*\}",
            m_walls.group(1),
        ):
            walls.append(((int(a), int(b)), (int(c), int(d))))

    return {
        "rows": rows,
        "cols": cols,
        "start": (start_r, start_c, start_h),
        "end": (end_r, end_c),
        "walls": walls,
    }


def maze_rect(rows: int, cols: int) -> np.ndarray:
    w, h = cols * CELL_PX, rows * CELL_PX
    return np.float32([[0, 0], [w, 0], [w, h], [0, h]])


def order_corners(points: Sequence[Sequence[float]]) -> np.ndarray:
    pts = np.asarray(points, dtype=np.float64).reshape(4, 2)
    sums = pts.sum(axis=1)
    diffs = np.diff(pts, axis=1).ravel()
    tl = pts[np.argmin(sums)]
    br = pts[np.argmax(sums)]
    tr = pts[np.argmin(diffs)]
    bl = pts[np.argmax(diffs)]
    return np.float32([tl, tr, br, bl])


def is_convex_quad(points: Sequence[Sequence[float]],
                   min_area: float = MIN_QUAD_AREA_PX) -> bool:
    pts = np.asarray(points, dtype=np.float64).reshape(-1, 2)
    if pts.shape[0] != 4:
        return False
    if cv2.contourArea(pts.astype(np.float32)) < min_area:
        return False
    for i in range(4):
        a = pts[(i + 1) % 4] - pts[i]
        b = pts[(i + 2) % 4] - pts[(i + 1) % 4]
        if abs(a[0] * b[1] - a[1] * b[0]) < 1e-9:
            return False
    crosses = []
    for i in range(4):
        a = pts[(i + 1) % 4] - pts[i]
        b = pts[(i + 2) % 4] - pts[(i + 1) % 4]
        crosses.append(a[0] * b[1] - a[1] * b[0])
    return all(c > 0 for c in crosses) or all(c < 0 for c in crosses)


def homography_from_points(image_points: Sequence[Sequence[float]],
                           rows: int, cols: int,
                           preserve_order: bool = False) -> Optional[np.ndarray]:
    ordered = (np.asarray(image_points, dtype=np.float32).reshape(4, 2)
               if preserve_order else order_corners(image_points))
    if not is_convex_quad(ordered):
        return None
    H = cv2.getPerspectiveTransform(ordered, maze_rect(rows, cols))
    if not np.all(np.isfinite(H)):
        return None
    return H


def detect_corner_markers(frame, detector) -> Optional[Dict[int, Tuple[float, float]]]:
    corners, ids, _ = detector.detectMarkers(frame)
    return corner_markers_from_detection(corners, ids)


def corner_markers_from_detection(corners, ids) -> Optional[Dict[int, Tuple[float, float]]]:
    """Pick the 4 corner markers out of an existing detectMarkers() result."""
    if ids is None:
        return None
    found: Dict[int, Tuple[float, float]] = {}
    for i, mid in enumerate(ids.flatten()):
        mid = int(mid)
        if mid in CORNER_IDS:
            pts = corners[i].reshape(4, 2).astype(np.float64)
            c = pts.mean(axis=0)
            found[mid] = (float(c[0]), float(c[1]))
    if len(found) == len(CORNER_IDS):
        return found
    return None


def build_calibration(image_points: Sequence[Sequence[float]],
                      frame_size: Tuple[int, int],
                      rows: int, cols: int, source: str,
                      preserve_order: bool = False) -> dict:
    ordered = (np.asarray(image_points, dtype=np.float32).reshape(4, 2)
               if preserve_order else order_corners(image_points))
    if not is_convex_quad(ordered):
        raise CalibrationError(
            "the 4 corner points do not form a valid convex quad "
            "(too small, duplicate points, or crossed order) — "
            "make sure all 4 markers are fully visible and flat")
    H = cv2.getPerspectiveTransform(ordered, maze_rect(rows, cols))
    if not np.all(np.isfinite(H)):
        raise CalibrationError("computed homography is not finite")
    return {
        "version": 1,
        "dict": DICT_NAME,
        "corner_ids": list(CORNER_IDS),
        "image_points": [[round(float(x), 2), round(float(y), 2)]
                         for x, y in ordered],
        "maze_points": maze_rect(rows, cols).tolist(),
        "maze_rows": rows,
        "maze_cols": cols,
        "cell_px": CELL_PX,
        "H": [[float(v) for v in row] for row in H],
        "frame_size": [int(frame_size[0]), int(frame_size[1])],
        "source": source,
        "created": _dt.datetime.now().isoformat(timespec="seconds"),
    }


def save_calibration(cal: dict, out_path: str = DEFAULT_OUT) -> None:
    with open(out_path, "w", encoding="utf-8") as f:
        json.dump(cal, f, indent=2)
        f.write("\n")


def load_calibration(path: str = DEFAULT_OUT) -> dict:
    if not os.path.isfile(path):
        raise CalibrationError(
            f"calibration not found: {path}\n"
            "run:  python calibrate.py --markers   (or --click / --image)")
    with open(path, "r", encoding="utf-8") as f:
        cal = json.load(f)
    for key in ("H", "maze_rows", "maze_cols", "cell_px"):
        if key not in cal:
            raise CalibrationError(f"{path} is missing '{key}' — re-run calibrate.py")
    H = np.asarray(cal["H"], dtype=np.float64)
    if H.shape != (3, 3) or not np.all(np.isfinite(H)):
        raise CalibrationError(f"{path} has an invalid homography — re-run calibrate.py")
    return cal


def homography(cal: dict) -> np.ndarray:
    return np.asarray(cal["H"], dtype=np.float64)


def compute_cell(H: np.ndarray, x: float, y: float,
                 rows: int, cols: int,
                 cell_px: int = CELL_PX) -> Optional[Tuple[int, int]]:
    pt = cv2.perspectiveTransform(
        np.array([[[float(x), float(y)]]], dtype=np.float64), H)
    px, py = float(pt[0, 0, 0]), float(pt[0, 0, 1])
    w, h = cols * cell_px, rows * cell_px
    if not (0.0 <= px < w and 0.0 <= py < h):
        return None
    col = int(px // cell_px)
    row = int(py // cell_px)
    if 0 <= row < rows and 0 <= col < cols:
        return (row, col)
    return None


def generate_markers() -> List[str]:
    dictionary, _ = _aruco()
    os.makedirs(MARKERS_DIR, exist_ok=True)
    specs = [(CAR_MARKER_ID, CAR_MM, "car")]
    specs += [(mid, CORNER_MM, "corner") for mid in CORNER_IDS]
    written = []
    for mid, mm, kind in specs:
        side_px = int(round(mm / 25.4 * PRINT_DPI))
        marker = cv2.aruco.generateImageMarker(dictionary, mid, side_px)
        module = max(4, side_px // 6)
        padded = cv2.copyMakeBorder(marker, module, module, module, module,
                                    cv2.BORDER_CONSTANT, value=255)
        name = f"marker_id{mid}_{kind}_{mm}mm.png"
        path = os.path.join(MARKERS_DIR, name)
        if not cv2.imwrite(path, padded):
            raise CalibrationError(f"cannot write {path}")
        written.append(path)
    print("Printable ArUco markers written to:")
    for p in written:
        print(f"  {p}")
    print()
    print("Print settings: 100% scale (\"Actual size\" — do NOT \"Fit to page\"),")
    print("borderless if possible. Cut along the white quiet zone.")
    print("Placement:")
    print(f"  - IDs 1-4 (corner, {CORNER_MM} mm): tape one at EACH of the four")
    print("    grid corners so the marker CENTERS sit on the outer corners of")
    print("    the corner cells (any ID at any corner is fine).")
    print(f"  - ID 0 (car, {CAR_MM} mm): tape flat on the car roof with the")
    print("    marker's TOP edge pointing in the direction the car drives.")
    return written


WARMUP_FRAMES = 10


def open_camera(camera_index: int):
    """Open a webcam with the right backend for this OS (shared with the tracker).

    DirectShow is used on Windows (faster/more reliable than MSMF); other
    platforms use OpenCV's default backend. Returns an opened VideoCapture or
    None if the index cannot be opened.
    """
    if sys.platform == "win32":
        cap = cv2.VideoCapture(camera_index, cv2.CAP_DSHOW)
    else:
        cap = cv2.VideoCapture(camera_index)
    if not cap.isOpened():
        cap.release()
        return None
    cap.set(cv2.CAP_PROP_FRAME_WIDTH, 640)
    cap.set(cv2.CAP_PROP_FRAME_HEIGHT, 480)
    cap.set(cv2.CAP_PROP_BUFFERSIZE, 1)
    return cap


def _warm_up(cap, n: int = WARMUP_FRAMES):
    """Wait for the camera to start streaming real (non-black) frames."""
    import time as _time
    ok, frame = False, None
    deadline = _time.monotonic() + 2.5
    count = 0
    while _time.monotonic() < deadline:
        ok, frame = cap.read()
        if ok and frame is not None:
            count += 1
            if count >= n and float(frame.mean()) > 2.0:
                return True, frame
        _time.sleep(0.05)
    return ok, frame


def _grab_frame(camera_index: int):
    cap = open_camera(camera_index)
    if cap is None:
        raise CalibrationError(
            f"cannot open camera index {camera_index} "
            f"(try --camera 1, or close other apps using the webcam)")
    ok, frame = _warm_up(cap)
    cap.release()
    if not ok or frame is None:
        raise CalibrationError(f"camera index {camera_index} opened but read no frame")
    return frame


def _auto_mode(frame, rows: int, cols: int, source: str,
               out_path: str) -> None:
    _, detector = _aruco()
    print("Looking for corner markers IDs 1-4 ... (SPACE = capture now, ESC = quit)")
    stable = 0
    while True:
        found = detect_corner_markers(frame, detector)
        display = frame.copy()
        corners, ids, _ = detector.detectMarkers(frame)
        if ids is not None:
            cv2.aruco.drawDetectedMarkers(display, corners, ids)
        if found is not None:
            stable += 1
            pts = np.asarray([found[mid] for mid in CORNER_IDS], dtype=np.float32)
            cv2.polylines(display, [pts.astype(np.int32)], True, (0, 255, 0), 2)
            status = f"4/4 corners found  ({stable}/{STABLE_FRAMES_TO_SAVE})"
            color = (0, 180, 0) if stable >= STABLE_FRAMES_TO_SAVE else (0, 200, 255)
        else:
            stable = 0
            status = "looking for corner markers IDs 1-4 ..."
            color = (0, 0, 255)
        cv2.putText(display, status, (10, 30), cv2.FONT_HERSHEY_SIMPLEX,
                    0.8, color, 2, cv2.LINE_AA)
        cv2.imshow("calibrate.py", display)
        key = cv2.waitKey(30) & 0xFF
        if key == 27:
            cv2.destroyAllWindows()
            raise CalibrationError("cancelled by user")
        if key == ord(" "):
            if found is None:
                print("  all 4 corner markers must be visible first")
                continue
            stable = STABLE_FRAMES_TO_SAVE
        if found is not None and stable >= STABLE_FRAMES_TO_SAVE:
            break
        ok, frame = _read_once()
        if not ok:
            raise CalibrationError("camera read failed during capture")
    cv2.destroyAllWindows()
    _save_from_detected(frame, found, rows, cols, source, out_path)


_cap_holder = {}


def _read_once():
    cap = _cap_holder.get("cap")
    if cap is None:
        return False, None
    return cap.read()


def _open_live_camera(camera_index: int):
    cap = open_camera(camera_index)
    if cap is None:
        raise CalibrationError(
            f"cannot open camera index {camera_index} "
            f"(try --camera 1, or close other apps using the webcam)")
    _cap_holder["cap"] = cap
    return cap


def _save_from_detected(frame, found, rows, cols, source, out_path):
    # Preserve exact physical ID order: TL=4, TR=3, BR=1, BL=2
    points = [found[mid] for mid in CORNER_IDS]
    cal = build_calibration(points, (frame.shape[1], frame.shape[0]),
                            rows, cols, source, preserve_order=True)
    save_calibration(cal, out_path)
    print(f"Saved {out_path}")
    print(f"  grid      : {rows} rows x {cols} cols (from app/config.h)")
    print(f"  frame     : {cal['frame_size'][0]}x{cal['frame_size'][1]}")
    print(f"  corners   : {cal['image_points']}")
    print(f"  source    : {source}")


def run_marker_mode(image_path: Optional[str], camera_index: int,
                    rows: int, cols: int, out_path: str) -> None:
    _, detector = _aruco()
    if image_path:
        frame = cv2.imread(image_path)
        if frame is None:
            raise CalibrationError(f"cannot read image: {image_path}")
        found = detect_corner_markers(frame, detector)
        if found is None:
            raise CalibrationError(
                "not all 4 corner markers (IDs 1-4) found in the photo — "
                "use --click to place them manually, or retake the photo "
                "with all 4 markers fully visible")
        _save_from_detected(frame, found, rows, cols, "image-markers", out_path)
        return
    cap = _open_live_camera(camera_index)
    try:
        ok, frame = _warm_up(cap)
        if not ok or frame is None:
            raise CalibrationError(f"camera {camera_index} read no frame")
        _auto_mode(frame, rows, cols, "markers", out_path)
    finally:
        cap.release()
        _cap_holder.pop("cap", None)
        cv2.destroyAllWindows()


def run_click_mode(image_path: Optional[str], camera_index: int,
                   rows: int, cols: int, out_path: str) -> None:
    if image_path:
        frame = cv2.imread(image_path)
        if frame is None:
            raise CalibrationError(f"cannot read image: {image_path}")
        source = "image-click"
    else:
        frame = _grab_frame(camera_index)
        source = "click"
    points: List[Tuple[int, int]] = []
    win = "calibrate.py --click"

    def on_mouse(event, x, y, _flags, _param):
        if event == cv2.EVENT_LBUTTONDOWN and len(points) < 4:
            points.append((x, y))
        elif event == cv2.EVENT_RBUTTONDOWN and points:
            points.pop()

    cv2.namedWindow(win, cv2.WINDOW_NORMAL)
    cv2.setMouseCallback(win, on_mouse)
    while True:
        display = frame.copy()
        for i, (x, y) in enumerate(points):
            cv2.circle(display, (x, y), 7, (0, 200, 255), -1)
            cv2.putText(display, str(i + 1), (x + 10, y - 10),
                        cv2.FONT_HERSHEY_SIMPLEX, 0.8, (0, 200, 255), 2,
                        cv2.LINE_AA)
        if len(points) < 4:
            prompt = f"click {_CORNER_LABELS[len(points)]}  " \
                     f"({len(points)}/4)   right-click = undo"
        else:
            prompt = "4 points set — ENTER/SPACE = save, ESC = cancel"
        cv2.putText(display, prompt, (10, 30), cv2.FONT_HERSHEY_SIMPLEX,
                    0.7, (0, 255, 0) if len(points) == 4 else (0, 0, 255),
                    2, cv2.LINE_AA)
        cv2.imshow(win, display)
        key = cv2.waitKey(30) & 0xFF
        if key == 27:
            break
        if key in (13, 32) and len(points) == 4:
            try:
                cal = build_calibration(
                    points, (frame.shape[1], frame.shape[0]),
                    rows, cols, source)
            except CalibrationError as exc:
                print(f"  invalid quad: {exc}")
                points.clear()
                continue
            save_calibration(cal, out_path)
            print(f"Saved {out_path}")
            print(f"  grid      : {rows} rows x {cols} cols (from app/config.h)")
            print(f"  corners   : {cal['image_points']}")
            print(f"  source    : {source}")
            break
    cv2.destroyAllWindows()


def main() -> int:
    ap = argparse.ArgumentParser(
        description="ArUco corner-marker / click homography calibration (M2)")
    mode = ap.add_mutually_exclusive_group()
    mode.add_argument("--gen-markers", action="store_true",
                      help="write printable marker PNGs and exit")
    mode.add_argument("--markers", action="store_true",
                      help="auto-detect corner markers (default mode)")
    mode.add_argument("--click", action="store_true",
                      help="manually click TL, TR, BR, BL")
    ap.add_argument("--image", default=None,
                    help="use a still photo instead of the live camera")
    ap.add_argument("--camera", type=int, default=0,
                    help="camera index (default 0)")
    ap.add_argument("--out", default=DEFAULT_OUT,
                    help="output JSON path (default laptop_vision/calibration.json)")
    args = ap.parse_args()

    try:
        if args.gen_markers:
            generate_markers()
            return 0
        rows, cols = read_maze_config()
        print(f"grid from app/config.h: {rows} rows x {cols} cols")
        if args.click:
            run_click_mode(args.image, args.camera, rows, cols, args.out)
        else:
            run_marker_mode(args.image, args.camera, rows, cols, args.out)
        return 0
    except CalibrationError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
    except cv2.error as exc:
        print(f"ERROR: OpenCV: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
