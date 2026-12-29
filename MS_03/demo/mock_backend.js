"use strict";
/* ==========================================================================
 * Standalone Browser Mock Backend for GitHub Live Demo (Zero Python Required)
 * Intercepts /api/* fetch & EventSource calls so the exact production app.js
 * runs 100% client-side in any static browser tab (including PS4 Gamepad!).
 * ========================================================================== */
(function () {
  const MSG_CODE_INVALID  = "CODE INVALID: ACCESS DENIED.";
  const MSG_AUTH_FAILED   = "AUTHENTICATION FAILED: PLACE HAND ON ORB TO ACTIVATE.";
  const MSG_WIN           = "You have successfully completed the maze!";
  const MSG_WALL_BLOCKED  = "WALL BLOCKED: Path obstructed — turn around!";
  const MSG_OUT_OF_BOUNDS = "EDGE BLOCKED: Maze boundary — turn around!";
  const MSG_NOT_AT_END    = "AUTO RESET is only available after pressing the limit switch!";

  const DELTA = { 0: [-1, 0], 1: [0, 1], 2: [1, 0], 3: [0, -1] };
  const INV_STEP = { up: "down", down: "up", left: "right", right: "left", slight_left: "slight_right", slight_right: "slight_left" };

  const CONFIG = {
    rows: 3,
    cols: 2,
    start: [2, 1, 3], // START (2,1) facing WEST (270 deg, looking left)
    end: [0, 0],      // REWARD (0,0) top-left
    walls: [
      [[1, 1], [2, 1]], // Wall 1: horizontal wall above START
      [[0, 0], [0, 1]]  // Wall 2: vertical wall right of REWARD
    ],
    trim_left: 195,
    trim_right: 215,
    pivot_left_ms: 950,
    pivot_right_ms: 750
  };

  function hasWall(r1, c1, r2, c2) {
    return CONFIG.walls.some((w) =>
      (w[0][0] === r1 && w[0][1] === c1 && w[1][0] === r2 && w[1][1] === c2) ||
      (w[1][0] === r1 && w[1][1] === c1 && w[0][0] === r2 && w[0][1] === c2)
    );
  }

  function clampCell(r, c, fr, fc) {
    if (r >= 0 && r < CONFIG.rows && c >= 0 && c < CONFIG.cols && !hasWall(fr, fc, r, c)) {
      return [r, c];
    }
    return [fr, fc];
  }

  const state = {
    phase: "locked",
    state_name: "KEYPAD_LOCKED",
    row: CONFIG.start[0],
    col: CONFIG.start[1],
    heading: CONFIG.start[2],
    orb: true,
    vision: null,
    message: "",
    message_seq: 0,
    moving: false,
    link: "mock",
    mode: "mock",
    vision_source: "mock",
    trim_left: CONFIG.trim_left,
    trim_right: CONFIG.trim_right,
    pivot_left_ms: CONFIG.pivot_left_ms,
    pivot_right_ms: CONFIG.pivot_right_ms,
    config: CONFIG
  };

  let gen = 0;
  let slipNext = false;
  let markerVisible = true;
  let history = [];
  const listeners = new Set();

  function snapshot() {
    return JSON.parse(JSON.stringify(state));
  }

  function emit() {
    const payload = JSON.stringify(snapshot());
    listeners.forEach((cb) => {
      try { cb({ data: payload }); } catch (e) {}
    });
  }

  function setMsg(txt) {
    state.message = txt;
    state.message_seq += 1;
  }

  function later(ms, fn) {
    const g = gen;
    setTimeout(() => { if (g === gen) fn(); }, ms);
  }

  function resetAll() {
    gen += 1;
    state.phase = "locked";
    state.state_name = "KEYPAD_LOCKED";
    state.row = CONFIG.start[0];
    state.col = CONFIG.start[1];
    state.heading = CONFIG.start[2];
    state.vision = null;
    state.moving = false;
    setMsg("");
    history = [];
    slipNext = false;
    markerVisible = true;
    emit();
  }

  function triggerWinSequence() {
    if (state.state_name === "KEYPAD_LOCKED" || state.state_name === "REWARD_SEQUENCE" || state.state_name === "WON") {
      return;
    }
    gen += 1;
    state.row = CONFIG.end[0];
    state.col = CONFIG.end[1];
    state.moving = true;
    state.state_name = "REWARD_SEQUENCE";
    setMsg("Limit switch triggered! Dropping reward plate & rotating servo 90°...");
    emit();

    // After servo 90 deg drop, execute Phase 4's automatic 1 step back to reveal plate
    later(1050, () => {
      if (history.length > 0 && history[history.length - 1] === "up") {
        history.pop();
      }
      const [dr, dc] = DELTA[state.heading];
      const [nr, nc] = clampCell(state.row - dr, state.col - dc, state.row, state.col);
      state.row = nr;
      state.col = nc;
      state.moving = false;
      state.state_name = "WON";
      state.phase = "won";
      setMsg(MSG_WIN);
      emit();
    });
  }

  function handleMove(dir) {
    if (state.phase === "locked" || state.state_name === "KEYPAD_LOCKED") return;
    if (!state.orb) {
      setMsg(MSG_AUTH_FAILED);
      emit();
      return;
    }
    if (state.state_name !== "READY" || state.moving) return;

    if (dir === "slight_left" || dir === "slight_right") {
      state.moving = true;
      state.state_name = "MOVING_STEP";
      emit();
      later(240, () => {
        history.push(dir);
        state.moving = false;
        state.state_name = "READY";
        emit();
      });
      return;
    }

    const [dr, dc] = DELTA[state.heading];
    let nr = state.row, nc = state.col, nh = state.heading;
    let hitEndSwitch = false;

    if (dir === "up" || dir === "down") {
      const s = dir === "up" ? 1 : -1;
      const tr = state.row + s * dr;
      const tc = state.col + s * dc;
      if (tr < 0 || tr >= CONFIG.rows || tc < 0 || tc >= CONFIG.cols) {
        if (dir === "up" && state.row === CONFIG.end[0] && state.col === CONFIG.end[1]) {
          // Pressing FORWARD inside END (0,0) drives into the physical limit switch!
          hitEndSwitch = true;
        } else {
          setMsg(MSG_OUT_OF_BOUNDS);
          emit();
          return;
        }
      } else if (hasWall(state.row, state.col, tr, tc)) {
        setMsg(MSG_WALL_BLOCKED);
        emit();
        return;
      } else {
        nr = tr;
        nc = tc;
      }
    } else if (dir === "left") {
      nh = (state.heading + 3) % 4;
    } else if (dir === "right") {
      nh = (state.heading + 1) % 4;
    } else {
      return;
    }

    state.moving = true;
    state.state_name = "MOVING_STEP";
    emit();

    later(560, () => {
      if (!state.orb) {
        state.moving = false;
        state.state_name = "READY";
        emit();
        return;
      }
      if (hitEndSwitch) {
        history.push("up");
        triggerWinSequence();
        return;
      }
      if (slipNext && (dir === "up" || dir === "down")) {
        slipNext = false;
        state.moving = false;
        state.vision = "DESYNC";
        state.state_name = "DESYNC_PAUSE";
        setMsg("DESYNC DETECTED: Wheel slip caught by overhead ArUco camera!");
        emit();
        later(1000, () => {
          state.vision = "SYNCED";
          state.state_name = markerVisible ? "READY" : "MARKER_LOST";
          emit();
        });
        return;
      }

      state.row = nr;
      state.col = nc;
      state.heading = nh;
      history.push(dir);
      state.moving = false;

      if (!markerVisible) {
        state.vision = "NOT_VISIBLE";
        state.state_name = "MARKER_LOST";
      } else {
        state.vision = "SYNCED";
        state.state_name = "READY";
      }
      emit();
    });
  }

  function runAutoReset() {
    if (state.phase !== "won" && state.state_name !== "WON") {
      setMsg(MSG_NOT_AT_END);
      emit();
      return false;
    }
    const steps = history.length > 0
      ? history.slice().reverse().map((d) => INV_STEP[d] || "down")
      : ["down", "left", "down"];

    state.phase = "play";
    state.moving = true;
    state.state_name = "MOVING_STEP";
    setMsg("Auto-returning to START (replaying LIFO inverse steps)...");
    emit();

    function stepNext() {
      if (steps.length === 0) {
        resetAll();
        return;
      }
      const d = steps.shift();
      state.moving = true;
      state.state_name = "MOVING_STEP";
      emit();

      later(460, () => {
        const [dr, dc] = DELTA[state.heading];
        if (d === "up") {
          [state.row, state.col] = clampCell(state.row + dr, state.col + dc, state.row, state.col);
        } else if (d === "down") {
          [state.row, state.col] = clampCell(state.row - dr, state.col - dc, state.row, state.col);
        } else if (d === "left") {
          state.heading = (state.heading + 3) % 4;
        } else if (d === "right") {
          state.heading = (state.heading + 1) % 4;
        }
        emit();
        later(steps.length > 0 ? 280 : 120, stepNext);
      });
    }

    stepNext();
    return true;
  }

  // ---- Intercept EventSource("/api/stream") ----
  const NativeEventSource = window.EventSource;
  window.EventSource = function MockEventSource(url) {
    if (typeof url === "string" && url.indexOf("/api/stream") !== -1) {
      const es = { onmessage: null, onerror: null, close() { listeners.delete(handler); } };
      const handler = (ev) => { if (typeof es.onmessage === "function") es.onmessage(ev); };
      listeners.add(handler);
      setTimeout(() => handler({ data: JSON.stringify(snapshot()) }), 20);
      return es;
    }
    return new NativeEventSource(url);
  };

  // ---- Intercept fetch("/api/*") ----
  const nativeFetch = window.fetch ? window.fetch.bind(window) : null;
  function jsonResp(obj, status = 200) {
    return Promise.resolve({
      ok: status >= 200 && status < 300,
      status,
      json: () => Promise.resolve(obj)
    });
  }

  window.fetch = function mockFetch(url, opts) {
    if (typeof url !== "string" || url.indexOf("/api/") === -1) {
      return nativeFetch ? nativeFetch(url, opts) : jsonResp({}, 404);
    }
    let body = {};
    if (opts && opts.body) {
      try { body = JSON.parse(opts.body); } catch (e) {}
    }

    if (url.endsWith("/api/state")) return jsonResp(snapshot());
    if (url.endsWith("/api/log"))   return jsonResp([]);

    if (url.endsWith("/api/key")) {
      const code = String(body.code || "");
      if (!/^\d{4}$/.test(code)) return jsonResp({ ok: false, error: "code must be 4 digits" }, 400);
      if (code === "4915") {
        state.phase = "play";
        state.state_name = "READY";
        state.vision = "SYNCED";
        setMsg("");
      } else {
        setMsg(MSG_CODE_INVALID);
      }
      emit();
      return jsonResp({ ok: true });
    }

    if (url.endsWith("/api/move")) {
      handleMove(body.dir);
      return jsonResp({ ok: true });
    }

    if (url.endsWith("/api/orb")) {
      state.orb = Boolean(body.on);
      if (!state.orb && state.moving) {
        gen += 1;
        state.moving = false;
        state.state_name = "READY";
      }
      emit();
      return jsonResp({ ok: true, on: state.orb });
    }

    if (url.endsWith("/api/trim")) {
      if (typeof body.left === "number") state.trim_left = body.left;
      if (typeof body.right === "number") state.trim_right = body.right;
      if (typeof body.pivot_left_ms === "number") state.pivot_left_ms = body.pivot_left_ms;
      if (typeof body.pivot_right_ms === "number") state.pivot_right_ms = body.pivot_right_ms;
      emit();
      return jsonResp({ ok: true });
    }

    if (url.endsWith("/api/reset")) {
      resetAll();
      return jsonResp({ ok: true });
    }

    if (url.endsWith("/api/auto_reset")) {
      return runAutoReset()
        ? jsonResp({ ok: true })
        : jsonResp({ ok: false, error: MSG_NOT_AT_END }, 400);
    }

    if (url.endsWith("/api/mock/orb")) {
      state.orb = Boolean(body.on);
      emit();
      return jsonResp({ ok: true });
    }
    if (url.endsWith("/api/mock/slip")) {
      slipNext = true;
      setMsg("Next forward/reverse move will simulate wheel slip (DESYNC)!");
      emit();
      return jsonResp({ ok: true });
    }
    if (url.endsWith("/api/mock/marker")) {
      markerVisible = Boolean(body.visible);
      if (!markerVisible && state.phase === "play") {
        state.vision = "NOT_VISIBLE";
        state.state_name = "MARKER_LOST";
      } else if (markerVisible && state.state_name === "MARKER_LOST") {
        state.vision = "SYNCED";
        state.state_name = "READY";
      }
      emit();
      return jsonResp({ ok: true });
    }
    if (url.endsWith("/api/mock/win")) {
      triggerWinSequence();
      return jsonResp({ ok: true });
    }

    return jsonResp({ ok: false, error: "unknown endpoint" }, 404);
  };

  // ---- Interactive "Auto-Demo Tour" & 1-Click PIN Fill ----
  let tourRunning = false;
  function sleep(ms) { return new Promise((r) => setTimeout(r, ms)); }

  async function runAutoDemoTour() {
    if (tourRunning) return;
    tourRunning = true;
    const btn = document.getElementById("demo-tour-btn");
    if (btn) btn.textContent = "⏳ running demo…";

    try {
      resetAll();
      await sleep(350);

      // 1. Tap 4 - 9 - 1 - 5 on the keypad
      const padBtns = Array.from(document.querySelectorAll("#keypad button"));
      const clickDigit = (d) => {
        const b = padBtns.find((el) => el.textContent === d);
        if (b) b.click();
      };
      for (const d of ["4", "9", "1", "5"]) {
        clickDigit(d);
        await sleep(220);
      }
      const startBtn = document.getElementById("start-btn");
      if (startBtn) startBtn.click();
      await sleep(950);

      // 2. Drive optimal path: Forward -> Turn R -> Slight L -> Forward -> Forward -> Hit Limit Switch!
      const seq = [
        ["b-up", 950],
        ["b-right", 950],
        ["b-slight-left", 550],
        ["b-up", 950],
        ["b-up", 950],
        ["b-up", 2300] // drives into limit switch -> servo 90 deg -> 1 step back -> WIN modal!
      ];
      for (const [id, waitMs] of seq) {
        if (!tourRunning) break;
        const el = document.getElementById(id);
        if (el && !el.disabled) el.click();
        await sleep(waitMs);
      }

      // 3. Pause on Win Modal so viewer sees it, then trigger LIFO Auto-Return!
      await sleep(1400);
      const winReset = document.getElementById("win-reset");
      if (winReset && state.phase === "won") {
        winReset.click();
      }
    } finally {
      tourRunning = false;
      if (btn) btn.textContent = "▶ auto-demo tour";
    }
  }

  window.addEventListener("DOMContentLoaded", () => {
    const pinBtn = document.getElementById("demo-pin-btn");
    if (pinBtn) {
      pinBtn.addEventListener("click", async () => {
        if (state.phase !== "locked") return;
        const padBtns = Array.from(document.querySelectorAll("#keypad button"));
        const clearBtn = padBtns.find((el) => el.textContent === "C");
        if (clearBtn) clearBtn.click();
        for (const d of ["4", "9", "1", "5"]) {
          const b = padBtns.find((el) => el.textContent === d);
          if (b) b.click();
          await sleep(110);
        }
        const startBtn = document.getElementById("start-btn");
        if (startBtn) startBtn.click();
      });
    }
    const tourBtn = document.getElementById("demo-tour-btn");
    if (tourBtn) tourBtn.addEventListener("click", runAutoDemoTour);
  });
})();
