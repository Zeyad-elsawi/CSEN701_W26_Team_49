"""
CONTRACT B — AI Vision <-> Web Server Interface (Member 2 <-> Member 1)

Owner: Member 2 (AI Vision Script — OpenCV + ArUco + A3 Homography)
Consumer: Member 1 (Flask Web Server + Serial Bridge in laptop_web/)

TODO (Member 2):
  1. Load homography calibration (from 4 A3 sheet corner ArUco markers or
     saved calibration.json) mapping camera pixels -> maze (row, col).
  2. Detect the car's roof ArUco marker (e.g., DICT_4X4_50, ID 0) in a
     background capture thread.
  3. Apply frame debouncing (N consistent frames) and marker-lost timeout
     so get_latest_state() returns clean, thread-safe readings.
"""

from __future__ import annotations

import time
from typing import Optional, TypedDict


class VisionState(TypedDict):
    # Coordinate convention: (row=0, col=0) is TOP-LEFT of overhead warped maze;
    # row increases downward (0..maze_rows-1), col increases rightward (0..maze_cols-1).
    visible: bool                 # True if car ArUco marker is currently tracked
    row: Optional[int]            # 0 .. maze_rows - 1, or None if not visible
    col: Optional[int]            # 0 .. maze_cols - 1, or None if not visible
    heading_deg: Optional[float]  # 0=North(up), 90=East(right), 180=South, 270=West
    timestamp: float              # time.monotonic() of last update


class VisionTracker:
    """Thread-safe overhead ArUco tracker stub (to be implemented by Member 2)."""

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
        self._state: VisionState = {
            "visible": False,
            "row": None,
            "col": None,
            "heading_deg": None,
            "timestamp": time.monotonic(),
        }

    def start(self) -> None:
        """Open the overhead webcam and start the background detection thread."""
        raise NotImplementedError("TODO (Member 2): implement camera capture & ArUco loop")

    def stop(self) -> None:
        """Stop the background detection thread and release the webcam."""
        raise NotImplementedError("TODO (Member 2): release VideoCapture cleanly")

    def get_latest_state(self) -> VisionState:
        """Return a thread-safe copy of the latest debounced car cell & visibility."""
        return dict(self._state)  # type: ignore[return-value]
