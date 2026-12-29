"use strict";
/* ==========================================================================
 * Team 49 — DEFENDER · LOGIC GRID 49 (Tasman Petrol SV OCTA HMI)
 * Pure front-end controller + 60 FPS Canvas FX (Zero firmware rebuild needed).
 * All server text is inserted via textContent (no innerHTML).
 * ========================================================================== */

const $ = (id) => document.getElementById(id);
const BLOCKED_STATES = new Set([
  "MOVING_STEP", "WAIT_VISION", "DESYNC_PAUSE",
  "MARKER_LOST", "REWARD_SEQUENCE", "WON"
]);
const KEY_TO_DIR = {
  ArrowUp: "up", ArrowDown: "down", ArrowLeft: "left", ArrowRight: "right",
  q: "slight_left", Q: "slight_left", e: "slight_right", E: "slight_right"
};
const HEADING_DELTA = [[-1, 0], [0, 1], [1, 0], [0, -1]]; // N, E, S, W
const HEADING_LABEL = ["0° N", "90° E", "180° S", "270° W"];

let st = null;            // latest snapshot from /api/stream or /api/state
let code = "";            // 4-digit keypad buffer
let gridKey = "";         // rendered grid signature
let lastSeq = -1;
let toastTimer = null;
let pollTimer = null;
let carAngle = null;      // cumulative shortest-turn rotation (deg)
let prevCell = null;      // [row, col] for automatic tire-track recording
let wheelTimer = null;
let ledTimers = [];
let winSpoken = false;
let beamsOn = true;
let pipOpen = false;
let sfxOn = true;
let audioCtx = null;

// Isolated Gamepad controller state (completely inactive while gamepadEnabled === false)
let gamepadEnabled = false;
let gamepadRaf = null;
let gpPrevButtons = {};
let gpStickLatched = false;

// 60 FPS Canvas FX state
let trailNodes = [];      // [{x, y, alpha}] smooth curved off-road chevron tire track waypoints
let visitedCells = [];    // [[r, c], ...] recorded path cells for inverse auto-return spline
let shockwaves = [];      // [{x, y, r, alpha}]
let autoSpline = null;    // [{x, y}] active during AUTO_RESET return

const DIR_VOICE = {
  up: "Moving forward",
  down: "Moving backward",
  left: "Moving left",
  right: "Moving right",
  slight_left: "Slight left",
  slight_right: "Slight right",
};

function speak(text) {
  if (!sfxOn) return;
  if (!("speechSynthesis" in window) || !text) return;
  try {
    window.speechSynthesis.cancel();
    const u = new SpeechSynthesisUtterance(text);
    u.rate = 1.05;
    u.volume = 1.0;
    window.speechSynthesis.speak(u);
  } catch (e) { /* ignore if speech synthesis unavailable */ }
}

/* ------------------------------------------- Synthesized Cockpit WebAudio */
function getAudioCtx() {
  if (!sfxOn) return null;
  try {
    const AC = window.AudioContext || window.webkitAudioContext;
    if (!AC) return null;
    if (!audioCtx) audioCtx = new AC();
    if (audioCtx.state === "suspended") audioCtx.resume();
    return audioCtx;
  } catch (e) {
    return null;
  }
}

function playTone(freqStart, freqEnd, durSec, type = "sine", gainPeak = 0.10, delaySec = 0) {
  const ctx = getAudioCtx();
  if (!ctx) return;
  try {
    const t0 = ctx.currentTime + delaySec;
    const osc = ctx.createOscillator();
    const g = ctx.createGain();
    osc.type = type;
    osc.frequency.setValueAtTime(freqStart, t0);
    if (freqEnd !== freqStart) {
      osc.frequency.exponentialRampToValueAtTime(Math.max(20, freqEnd), t0 + durSec);
    }
    g.gain.setValueAtTime(0.0001, t0);
    g.gain.exponentialRampToValueAtTime(gainPeak, t0 + Math.min(0.02, durSec * 0.25));
    g.gain.exponentialRampToValueAtTime(0.0001, t0 + durSec);
    osc.connect(g);
    g.connect(ctx.destination);
    osc.start(t0);
    osc.stop(t0 + durSec + 0.02);
  } catch (e) { /* isolated audio guard */ }
}

function sfxKeyTap() {
  playTone(920, 620, 0.038, "triangle", 0.07);
}

function sfxIgnition() {
  const ctx = getAudioCtx();
  if (!ctx) return;
  try {
    // Low filtered Defender V8 starter catch + idle settle
    const t0 = ctx.currentTime;
    const osc = ctx.createOscillator();
    const filt = ctx.createBiquadFilter();
    const g = ctx.createGain();
    osc.type = "sawtooth";
    osc.frequency.setValueAtTime(58, t0);
    osc.frequency.exponentialRampToValueAtTime(142, t0 + 0.24);
    osc.frequency.exponentialRampToValueAtTime(86, t0 + 0.48);
    filt.type = "lowpass";
    filt.frequency.setValueAtTime(240, t0);
    g.gain.setValueAtTime(0.0001, t0);
    g.gain.exponentialRampToValueAtTime(0.14, t0 + 0.08);
    g.gain.exponentialRampToValueAtTime(0.0001, t0 + 0.50);
    osc.connect(filt);
    filt.connect(g);
    g.connect(ctx.destination);
    osc.start(t0);
    osc.stop(t0 + 0.52);
    // Pivi Pro dual welcome chime
    playTone(587.33, 587.33, 0.14, "sine", 0.08, 0.18);
    playTone(880.00, 880.00, 0.24, "sine", 0.09, 0.30);
  } catch (e) { /* isolated audio guard */ }
}

function sfxInvalidCode() {
  playTone(170, 145, 0.13, "sawtooth", 0.10, 0);
  playTone(145, 120, 0.16, "sawtooth", 0.10, 0.16);
}

function sfxThrottle() {
  const ctx = getAudioCtx();
  if (!ctx) return;
  try {
    const t0 = ctx.currentTime;
    const osc = ctx.createOscillator();
    const filt = ctx.createBiquadFilter();
    const g = ctx.createGain();
    osc.type = "sawtooth";
    osc.frequency.setValueAtTime(76, t0);
    osc.frequency.exponentialRampToValueAtTime(138, t0 + 0.28);
    osc.frequency.exponentialRampToValueAtTime(98, t0 + 0.52);
    filt.type = "lowpass";
    filt.frequency.setValueAtTime(230, t0);
    g.gain.setValueAtTime(0.0001, t0);
    g.gain.exponentialRampToValueAtTime(0.11, t0 + 0.05);
    g.gain.exponentialRampToValueAtTime(0.0001, t0 + 0.54);
    osc.connect(filt);
    filt.connect(g);
    g.connect(ctx.destination);
    osc.start(t0);
    osc.stop(t0 + 0.56);
  } catch (e) { /* isolated audio guard */ }
}

function sfxReverse() {
  // Classic SUV reverse backup double-beep (beep ... beep)
  playTone(1046.5, 1046.5, 0.11, "sine", 0.09, 0.00);
  playTone(1046.5, 1046.5, 0.11, "sine", 0.09, 0.24);
}

function sfxShift(slight = false) {
  if (slight) {
    playTone(1250, 880, 0.045, "triangle", 0.07, 0);
  } else {
    playTone(1420, 760, 0.055, "triangle", 0.09, 0);
    playTone(110, 145, 0.18, "sine", 0.06, 0.03);
  }
}

function sfxBlocked() {
  // Triple proximity-radar warning ping
  playTone(1480, 1480, 0.065, "square", 0.065, 0.00);
  playTone(1480, 1480, 0.065, "square", 0.065, 0.10);
  playTone(1180, 1020, 0.110, "square", 0.070, 0.20);
}

function sfxOrb(on) {
  if (on) {
    playTone(523.25, 523.25, 0.10, "sine", 0.08, 0.00);
    playTone(783.99, 783.99, 0.16, "sine", 0.09, 0.09);
  } else {
    playTone(580, 310, 0.20, "sawtooth", 0.08, 0.00);
  }
}

function sfxWin() {
  playTone(523.25, 523.25, 0.13, "sine", 0.09, 0.00);
  playTone(659.25, 659.25, 0.13, "sine", 0.09, 0.11);
  playTone(783.99, 783.99, 0.14, "sine", 0.09, 0.22);
  playTone(1046.50, 1046.50, 0.32, "sine", 0.11, 0.34);
}

/* ----------------------------------------------------------------- network */
async function post(url, body) {
  try {
    const r = await fetch(url, {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(body || {}),
    });
    const data = await r.json().catch(() => ({}));
    if (!r.ok) showToast(data.error ? "ERROR: " + data.error : "Request failed");
    return r.ok;
  } catch (e) {
    showToast("Server unreachable");
    return false;
  }
}

function showToast(text, ms = 3500) {
  const t = $("toast");
  if (!t) return;
  if (!text) { t.classList.add("hidden"); return; }
  t.textContent = text;
  t.classList.remove("hidden");
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => t.classList.add("hidden"), ms);
}

/* ----------------------------------------------------------- Phase 1 Vault */
function renderCode() {
  $("code-display").textContent = (code + "----").slice(0, 4).split("").join(" ");
}

function buildKeypad() {
  const pad = $("keypad");
  ["1", "2", "3", "4", "5", "6", "7", "8", "9", "C", "0", "⌫"].forEach((k) => {
    const b = document.createElement("button");
    b.type = "button";
    b.textContent = k;
    b.addEventListener("click", () => pressKey(k));
    pad.appendChild(b);
  });
}

function pressKey(k) {
  sfxKeyTap();
  if (k === "C") code = "";
  else if (k === "⌫") code = code.slice(0, -1);
  else if (code.length < 4) code += k;
  renderCode();
}

async function submitCode() {
  if (code.length !== 4) { showToast("Enter 4 digits first", 2000); return; }
  const card = $("showcase-card");
  if (card) {
    card.classList.add("unlocking");
    setTimeout(() => card.classList.remove("unlocking"), 700);
  }
  const ok = await post("/api/key", { code });
  if (ok) { code = ""; renderCode(); }
}

/* ------------------------------------------------ Vehicle & Cockpit FX */
function leds() { return Array.from(document.querySelectorAll("#leds .led")); }

function clearLeds() {
  ledTimers.forEach(clearTimeout);
  ledTimers = [];
  leds().forEach((l) => l.classList.remove("on"));
}

function setWheelScreen(gear, label) {
  $("wheel-gear").textContent = gear;
  $("wheel-label").textContent = label;
}

function setSteerReadout(degText) {
  const sr = $("steer-readout");
  if (sr) sr.textContent = "STEER · " + degText;
}

function steerFrontTires(deg) {
  const fl = $("tire-fl"), fr = $("tire-fr");
  const vis = deg === 0 ? "0" : "1";
  if (fl) {
    fl.setAttribute("transform", `translate(24, 62) rotate(${deg})`);
    fl.setAttribute("opacity", vis);
  }
  if (fr) {
    fr.setAttribute("transform", `translate(116, 62) rotate(${deg})`);
    fr.setAttribute("opacity", vis);
  }
}

function setBrakeLights(on) {
  const bl = $("brake-lights");
  if (bl) bl.setAttribute("opacity", on ? "0.95" : "0");
}

function setInclinometer(pitchDeg, rollDeg, customText) {
  const ic = $("inclino-car");
  const iv = $("inclino-vals");
  if (ic) {
    const rot = -pitchDeg * 1.4 + rollDeg * 0.6;
    const ty = -pitchDeg * 0.5;
    ic.style.transform = `translateY(${ty}px) rotate(${rot}deg)`;
  }
  if (iv) {
    iv.textContent = customText || `PITCH ${pitchDeg >= 0 ? "+" : ""}${pitchDeg}° · ROLL ${rollDeg >= 0 ? "+" : ""}${rollDeg}°`;
  }
}

function setRpmOffset(offset, color = "#d5dce4") {
  const arc = $("rpm-arc");
  if (!arc) return;
  arc.setAttribute("stroke-dashoffset", String(offset));
  arc.setAttribute("stroke", color);
}

/* Animate steering wheel, paddles, RPM arc, front tires, brake lights & inclinometer */
function wheelAction(dir, blocked = false) {
  const w = $("wheel");
  clearTimeout(wheelTimer);
  clearLeds();
  w.classList.remove("turn-left", "turn-right", "slight-left", "slight-right", "throttle", "reverse");
  $("paddle-l").classList.remove("active");
  $("paddle-r").classList.remove("active");
  void w.getBoundingClientRect();

  const all = leds();

  if (blocked) {
    setBrakeLights(true);
    setWheelScreen("!", "BLOCKED");
    setRpmOffset(135, "#ff6b35");
    setInclinometer(-4, 0, "ABS BRAKE · LOCK");
    all.forEach((l) => l.classList.add("on"));
    wheelTimer = setTimeout(() => {
      setBrakeLights(false);
      setRpmOffset(420);
      setInclinometer(0, 0);
      clearLeds();
      idleWheelScreen();
    }, 780);
    return;
  }

  if (dir === "left" || dir === "right") {
    const isLeft = dir === "left";
    w.classList.add(isLeft ? "turn-left" : "turn-right");
    $(isLeft ? "paddle-l" : "paddle-r").classList.add("active");
    steerFrontTires(isLeft ? -26 : 26);
    setSteerReadout(isLeft ? "-74° L" : "+74° R");
    setWheelScreen(isLeft ? "◀" : "▶", isLeft ? "PIVOT LEFT" : "PIVOT RIGHT");
    setRpmOffset(245);
    setInclinometer(0, isLeft ? 4 : -4);
    const order = isLeft ? all : all.slice().reverse();
    order.slice(0, 5).forEach((l, i) =>
      ledTimers.push(setTimeout(() => l.classList.add("on"), i * 55))
    );
  } else if (dir === "slight_left" || dir === "slight_right") {
    const isLeft = dir === "slight_left";
    w.classList.add(isLeft ? "slight-left" : "slight-right");
    steerFrontTires(isLeft ? -10 : 10);
    setSteerReadout(isLeft ? "-15% L" : "+15% R");
    setWheelScreen(isLeft ? "↺" : "↻", isLeft ? "SLIGHT LEFT" : "SLIGHT RIGHT");
    setRpmOffset(340);
    setInclinometer(0, isLeft ? 1 : -1);
    const order = isLeft ? all : all.slice().reverse();
    order.slice(0, 2).forEach((l, i) =>
      ledTimers.push(setTimeout(() => l.classList.add("on"), i * 55))
    );
  } else if (dir === "up") {
    w.classList.add("throttle");
    steerFrontTires(0);
    setSteerReadout("0°");
    setWheelScreen("D1", "THROTTLE");
    setRpmOffset(115);
    setInclinometer(3, 0);
    all.forEach((l, i) =>
      ledTimers.push(setTimeout(() => l.classList.add("on"), i * 50))
    );
    ledTimers.push(setTimeout(() => all.forEach((l) => l.classList.remove("on")), 680));
    ledTimers.push(setTimeout(() => all.forEach((l) => l.classList.add("on")), 780));
  } else if (dir === "down") {
    w.classList.add("reverse");
    steerFrontTires(0);
    setSteerReadout("0°");
    setBrakeLights(true);
    setWheelScreen("R", "REVERSE");
    setRpmOffset(265, "#f5a623");
    setInclinometer(-3, 0);
    const ambers = all.filter((l) => l.classList.contains("r") || l.classList.contains("b"));
    [0, 240, 480].forEach((t) => {
      ledTimers.push(setTimeout(() => ambers.forEach((l) => l.classList.add("on")), t));
      ledTimers.push(setTimeout(() => ambers.forEach((l) => l.classList.remove("on")), t + 140));
    });
  }

  wheelTimer = setTimeout(() => {
    w.classList.remove("turn-left", "turn-right", "slight-left", "slight-right", "throttle", "reverse");
    $("paddle-l").classList.remove("active");
    $("paddle-r").classList.remove("active");
    steerFrontTires(0);
    setSteerReadout("0°");
    setBrakeLights(false);
    setRpmOffset(420);
    setInclinometer(0, 0);
    clearLeds();
    idleWheelScreen();
  }, 920);
}

function idleWheelScreen() {
  if (!st) { setWheelScreen("N", "READY"); return; }
  const label = st.state_name === "READY" ? "READY" : st.state_name.replace(/_/g, " ");
  setWheelScreen(st.state_name === "MOVING_STEP" ? "D" : "N", label.slice(0, 14));
}

function flashButton(dir) {
  const b = document.querySelector(`.dpad button[data-dir="${dir}"]`);
  if (!b) return;
  b.classList.add("pressed");
  setTimeout(() => b.classList.remove("pressed"), 230);
}

/* ----------------------------------------------------- Wall & Sonar Checks */
function hasWallBetween(cfg, r1, c1, r2, c2) {
  const walls = (cfg && cfg.walls) || [];
  for (const w of walls) {
    if ((w[0][0] === r1 && w[0][1] === c1 && w[1][0] === r2 && w[1][1] === c2) ||
        (w[1][0] === r1 && w[1][1] === c1 && w[0][0] === r2 && w[0][1] === c2)) {
      return true;
    }
  }
  return false;
}

function checkBlockedMove(s, dir) {
  if (!s || !s.config || (dir !== "up" && dir !== "down")) return null;
  const h = ((s.heading || 0) % 4 + 4) % 4;
  const [dr, dc] = HEADING_DELTA[h];
  const sign = dir === "up" ? 1 : -1;
  const nr = s.row + sign * dr;
  const nc = s.col + sign * dc;
  if (nr < 0 || nr >= s.config.rows || nc < 0 || nc >= s.config.cols) {
    if (dir === "up" && s.row === s.config.end[0] && s.col === s.config.end[1]) {
      return null; // Unlimited forward movement in the END cell (0,0) ONLY
    }
    return { kind: "edge", nr, nc };
  }
  if (hasWallBetween(s.config, s.row, s.col, nr, nc)) {
    return { kind: "wall", nr, nc };
  }
  return null;
}

function cellCenterCanvas(r, c) {
  const maze = $("maze");
  const canvas = $("fx-canvas");
  if (!maze || !canvas || !st || !st.config) return null;
  const cells = maze.querySelectorAll(".cell");
  const el = cells[r * st.config.cols + c];
  if (!el) return null;
  return {
    x: el.offsetLeft - canvas.offsetLeft + el.offsetWidth / 2,
    y: el.offsetTop - canvas.offsetTop + el.offsetHeight / 2,
  };
}

function spawnWallShockwave(r1, c1, r2, c2) {
  const canvas = $("fx-canvas");
  const a = cellCenterCanvas(r1, c1);
  if (!a || !canvas || !st || !st.config) return;
  let sx = a.x, sy = a.y;
  if (r2 < 0) sy = 4;
  else if (r2 >= st.config.rows) sy = canvas.height - 4;
  else if (c2 < 0) sx = 4;
  else if (c2 >= st.config.cols) sx = canvas.width - 4;
  else {
    const b = cellCenterCanvas(r2, c2);
    if (b) { sx = (a.x + b.x) / 2; sy = (a.y + b.y) / 2; }
  }
  shockwaves.push({ x: sx, y: sy, r: 6, alpha: 1.0 });
  shockwaves.push({ x: sx, y: sy, r: 1, alpha: 0.75 });
}

function flashWallBetween(r1, c1, r2, c2) {
  const keyA = `${r1},${c1}`, keyB = `${r2},${c2}`;
  document.querySelectorAll(".wall-bar").forEach((b) => {
    const match = (b.dataset.a === keyA && b.dataset.b === keyB) ||
                  (b.dataset.a === keyB && b.dataset.b === keyA);
    if (match || r2 < 0 || c2 < 0) {
      b.classList.remove("hit");
      void b.offsetWidth;
      b.classList.add("hit");
    }
  });
}

function drive(dir) {
  const b = document.querySelector(`.dpad button[data-dir="${dir}"]`);
  if (!b || b.disabled) return;
  flashButton(dir);
  if (st && st.orb === false) {
    sfxBlocked();
    wheelAction(dir, true);
    post("/api/move", { dir });
    return;
  }
  const blocked = st && st.orb !== false ? checkBlockedMove(st, dir) : null;
  if (blocked) {
    sfxBlocked();
    flashWallBetween(st.row, st.col, blocked.nr, blocked.nc);
    spawnWallShockwave(st.row, st.col, blocked.nr, blocked.nc);
    wheelAction(dir, true);
    speak(blocked.kind === "wall" ? "Wall ahead, blocked" : "Boundary ahead, blocked");
    post("/api/move", { dir });
    return;
  }
  if (dir === "up") sfxThrottle();
  else if (dir === "down") sfxReverse();
  else if (dir === "slight_left" || dir === "slight_right") sfxShift(true);
  else sfxShift(false);
  wheelAction(dir, false);
  if (!st || st.orb !== false) speak(DIR_VOICE[dir]);
  post("/api/move", { dir });
}

/* ----------------------------------------------------------- 3x2 Maze DOM */
function buildMaze(cfg) {
  const maze = $("maze");
  const car = $("car");
  maze.querySelectorAll(".cell, .wall-bar, .aruco").forEach((e) => e.remove());
  maze.style.gridTemplateColumns = `repeat(${cfg.cols}, 1fr)`;
  maze.classList.toggle("portrait", cfg.rows > cfg.cols);

  for (let r = 0; r < cfg.rows; r++) {
    for (let c = 0; c < cfg.cols; c++) {
      const cell = document.createElement("div");
      cell.className = "cell";
      if (r === cfg.start[0] && c === cfg.start[1]) {
        cell.classList.add("start");
        cell.textContent = "START";
      }
      if (r === cfg.end[0] && c === cfg.end[1]) {
        cell.classList.add("end");
        cell.textContent = "REWARD";
      }
      const id = document.createElement("span");
      id.className = "cell-id";
      id.textContent = `r${r}c${c}`;
      cell.appendChild(id);
      maze.insertBefore(cell, car);
    }
  }

  (cfg.walls || []).forEach((w) => {
    const bar = document.createElement("div");
    const vertical = w[0][0] === w[1][0];
    bar.className = "wall-bar " + (vertical ? "v" : "h");
    bar.dataset.a = w[0].join(",");
    bar.dataset.b = w[1].join(",");
    maze.insertBefore(bar, car);
  });

  [["tl", 4], ["tr", 3], ["br", 1], ["bl", 2]].forEach(([pos, id]) => {
    const t = document.createElement("div");
    t.className = "aruco " + pos;
    t.textContent = String(id);
    maze.insertBefore(t, car);
  });

  syncCanvasSize();
}

function syncCanvasSize() {
  const canvas = $("fx-canvas");
  if (!canvas) return;
  const w = canvas.clientWidth, h = canvas.clientHeight;
  if (w > 0 && h > 0 && (canvas.width !== w || canvas.height !== h)) {
    canvas.width = w;
    canvas.height = h;
  }
}

function layoutWalls() {
  const maze = $("maze");
  if (!st || !st.config) return;
  syncCanvasSize();
  const cols = st.config.cols;
  const cells = maze.querySelectorAll(".cell");
  const T = 11;
  maze.querySelectorAll(".wall-bar").forEach((bar) => {
    const [r1, c1] = bar.dataset.a.split(",").map(Number);
    const [r2, c2] = bar.dataset.b.split(",").map(Number);
    const a = cells[r1 * cols + c1];
    const b = cells[r2 * cols + c2];
    if (!a || !b) return;
    if (r1 === r2) {
      const x = (Math.max(a.offsetLeft, b.offsetLeft) + Math.min(a.offsetLeft, b.offsetLeft) + a.offsetWidth) / 2;
      bar.style.left = `${x - T / 2}px`;
      bar.style.top = `${a.offsetTop}px`;
      bar.style.width = `${T}px`;
      bar.style.height = `${a.offsetHeight}px`;
    } else {
      const y = (Math.max(a.offsetTop, b.offsetTop) + Math.min(a.offsetTop, b.offsetTop) + a.offsetHeight) / 2;
      bar.style.left = `${a.offsetLeft}px`;
      bar.style.top = `${y - T / 2}px`;
      bar.style.width = `${a.offsetWidth}px`;
      bar.style.height = `${T}px`;
    }
  });
}

function placeCar(s) {
  const car = $("car");
  const maze = $("maze");
  const cells = maze.querySelectorAll(".cell");
  const idx = s.row * s.config.cols + s.col;
  const cell = cells[idx];

  // Record curved off-road mud-terrain tire-track waypoints whenever the Defender changes cell
  if (prevCell && (prevCell[0] !== s.row || prevCell[1] !== s.col)) {
    const p0 = cellCenterCanvas(prevCell[0], prevCell[1]);
    const p1 = cellCenterCanvas(s.row, s.col);
    if (p0 && p1) {
      if (trailNodes.length === 0) {
        trailNodes.push({ x: p0.x, y: p0.y, alpha: 0.92 });
      }
      trailNodes.push({ x: p1.x, y: p1.y, alpha: 0.95 });
      if (trailNodes.length > 10) trailNodes.shift();
    }
  }
  if (visitedCells.length === 0 ||
      visitedCells[visitedCells.length - 1][0] !== s.row ||
      visitedCells[visitedCells.length - 1][1] !== s.col) {
    visitedCells.push([s.row, s.col]);
    if (visitedCells.length > 32) visitedCells.shift();
  }
  prevCell = [s.row, s.col];

  if (cell) {
    car.style.left = `${cell.offsetLeft}px`;
    car.style.top = `${cell.offsetTop}px`;
    car.style.width = `${cell.offsetWidth}px`;
    car.style.height = `${cell.offsetHeight}px`;
  }

  const hIdx = ((s.heading || 0) % 4 + 4) % 4;
  const target = hIdx * 90;
  if (carAngle === null) carAngle = target;
  else {
    const delta = ((target - carAngle) % 360 + 540) % 360 - 180;
    carAngle += delta;
  }
  $("car-svg").style.transform = `rotate(${carAngle}deg)`;
  car.classList.toggle("driving", !!s.moving);

  const pc = $("pose-cell"), ph = $("pose-head");
  if (pc) pc.textContent = `r${s.row}c${s.col}`;
  if (ph) ph.textContent = HEADING_LABEL[hIdx];
}

function sampleRoundedSpline(nodes) {
  /* Build a smooth corner-rounded path (quadratic Bezier corners) through cell waypoints */
  if (nodes.length < 2) return [];
  const pts = [];
  const R = 38; // corner bend radius (px) for natural 4x4 turning arc
  pts.push({ x: nodes[0].x, y: nodes[0].y, alpha: nodes[0].alpha });

  for (let i = 1; i < nodes.length - 1; i++) {
    const prev = nodes[i - 1], cur = nodes[i], next = nodes[i + 1];
    const d1x = cur.x - prev.x, d1y = cur.y - prev.y;
    const d2x = next.x - cur.x, d2y = next.y - cur.y;
    const l1 = Math.hypot(d1x, d1y) || 1, l2 = Math.hypot(d2x, d2y) || 1;
    const r = Math.min(R, l1 * 0.45, l2 * 0.45);
    const enter = { x: cur.x - (d1x / l1) * r, y: cur.y - (d1y / l1) * r, alpha: cur.alpha };
    const exit  = { x: cur.x + (d2x / l2) * r, y: cur.y + (d2y / l2) * r, alpha: cur.alpha };
    pts.push(enter);
    for (let s = 1; s <= 7; s++) {
      const t = s / 8, mt = 1 - t;
      pts.push({
        x: mt * mt * enter.x + 2 * mt * t * cur.x + t * t * exit.x,
        y: mt * mt * enter.y + 2 * mt * t * cur.y + t * t * exit.y,
        alpha: cur.alpha,
      });
    }
    pts.push(exit);
  }
  const last = nodes[nodes.length - 1];
  pts.push({ x: last.x, y: last.y, alpha: last.alpha });
  return pts;
}

function drawOffroadTireTracks(ctx) {
  for (let i = trailNodes.length - 1; i >= 0; i--) {
    trailNodes[i].alpha *= 0.9972;
  }
  while (trailNodes.length > 0 && trailNodes[0].alpha < 0.06) {
    trailNodes.shift();
  }
  if (trailNodes.length < 2) return;

  const poly = sampleRoundedSpline(trailNodes);
  if (poly.length < 2) return;

  const TRACK_HALF = 17.5; // half-track width matching Defender left/right wheels
  const STEP_PX = 7.0;     // mud-terrain tread lug pitch
  let carry = 0;
  let lugIdx = 0;

  for (let i = 0; i < poly.length - 1; i++) {
    const a = poly[i], b = poly[i + 1];
    const dx = b.x - a.x, dy = b.y - a.y;
    const segLen = Math.hypot(dx, dy);
    if (segLen < 0.5) continue;
    const tx = dx / segLen, ty = dy / segLen;
    const nx = -ty, ny = tx;

    // Subtle dark rubber tire base contact shadow along each wheel path
    [-1, 1].forEach((side) => {
      ctx.strokeStyle = `rgba(8, 9, 11, ${a.alpha * 0.55})`;
      ctx.lineWidth = 7.5;
      ctx.beginPath();
      ctx.moveTo(a.x + nx * TRACK_HALF * side, a.y + ny * TRACK_HALF * side);
      ctx.lineTo(b.x + nx * TRACK_HALF * side, b.y + ny * TRACK_HALF * side);
      ctx.stroke();
    });

    // Stamp realistic graphite/asphalt mud-terrain chevron lugs & shoulder blocks
    let dist = carry;
    while (dist <= segLen) {
      const u = dist / segLen;
      const cx = a.x + dx * u, cy = a.y + dy * u;
      const al = (a.alpha * (1 - u) + b.alpha * u) * 0.48;

      [-1, 1].forEach((side) => {
        const wx = cx + nx * TRACK_HALF * side;
        const wy = cy + ny * TRACK_HALF * side;

        ctx.save();
        ctx.translate(wx, wy);
        ctx.rotate(Math.atan2(ty, tx));

        // Left & right angled V-chevron rubber tread lugs
        ctx.fillStyle = `rgba(165, 173, 184, ${al})`;
        ctx.beginPath();
        ctx.moveTo(-1.8, -3.4);
        ctx.lineTo(1.6, -0.5);
        ctx.lineTo(0.2, -0.5);
        ctx.lineTo(-2.8, -2.5);
        ctx.closePath();
        ctx.fill();

        ctx.beginPath();
        ctx.moveTo(-1.8, 3.4);
        ctx.lineTo(1.6, 0.5);
        ctx.lineTo(0.2, 0.5);
        ctx.lineTo(-2.8, 2.5);
        ctx.closePath();
        ctx.fill();

        // Alternating outer shoulder mud-biters
        const shY = (lugIdx % 2 === 0) ? -4.3 : 3.1;
        ctx.fillStyle = `rgba(210, 216, 224, ${al * 0.72})`;
        ctx.fillRect(-1.4, shY, 2.6, 1.2);

        ctx.restore();
      });

      lugIdx++;
      dist += STEP_PX;
    }
    carry = dist - segLen;
  }
}

/* ------------------------------------------------- 60 FPS Canvas FX Loop */
function renderFXLoop() {
  const canvas = $("fx-canvas");
  if (canvas && canvas.width > 0 && canvas.height > 0) {
    const ctx = canvas.getContext("2d");
    ctx.clearRect(0, 0, canvas.width, canvas.height);

    // 1. Curved dual off-road mud-terrain chevron tire tracks
    drawOffroadTireTracks(ctx);

    // 2. Autopilot return waypoint spline (during AUTO_RESET)
    if (autoSpline && autoSpline.length > 1) {
      ctx.strokeStyle = "rgba(226, 232, 240, 0.85)";
      ctx.lineWidth = 3.2;
      ctx.setLineDash([8, 6]);
      ctx.beginPath();
      ctx.moveTo(autoSpline[0].x, autoSpline[0].y);
      for (let i = 1; i < autoSpline.length; i++) {
        ctx.lineTo(autoSpline[i].x, autoSpline[i].y);
      }
      ctx.stroke();
      ctx.setLineDash([]);
    }

    // 3. Expanding LiDAR / Sonar wall-collision shockwave rings
    for (let i = shockwaves.length - 1; i >= 0; i--) {
      const sw = shockwaves[i];
      sw.r += 2.0;
      sw.alpha -= 0.032;
      if (sw.alpha <= 0) { shockwaves.splice(i, 1); continue; }
      ctx.strokeStyle = `rgba(255, 107, 53, ${sw.alpha})`;
      ctx.lineWidth = 2.8;
      ctx.beginPath();
      ctx.arc(sw.x, sw.y, sw.r, 0, Math.PI * 2);
      ctx.stroke();
    }
  }
  requestAnimationFrame(renderFXLoop);
}

/* ------------------------------------------------------------------ render */
function visionText(s) {
  if (s.state_name === "DESYNC_PAUSE") return ["DESYNC DETECTED", "desync"];
  if (s.state_name === "MARKER_LOST") return ["CAR NOT VISIBLE", "lost"];
  if (s.vision === "DESYNC") return ["DESYNC DETECTED", "desync"];
  if (s.vision === "NOT_VISIBLE") return ["CAR NOT VISIBLE", "lost"];
  if (s.vision === "SYNCED") return ["VISION SYNCED", "synced"];
  return ["READY", "synced"];
}

function render(s) {
  const wasLocked = st ? st.phase === "locked" : true;
  st = s;
  if (wasLocked && s.phase === "play") {
    sfxIgnition();
  }
  const linkOk = s.link === "connected" || s.link === "mock";

  const link = $("link");
  link.textContent = "link: " + s.link;
  link.className = "badge " + (linkOk ? "ok" : "bad");
  $("state").textContent = "state: " + s.state_name;

  const vs = $("vision-src");
  vs.textContent = "vision: " + s.vision_source;
  vs.classList.remove("hidden");

  const hasCam = s.vision_source === "camera";
  const camTab = $("cam-tab"), pipBtn = $("pip-btn");
  if (camTab) camTab.classList.toggle("hidden", !hasCam);
  if (pipBtn) pipBtn.classList.toggle("hidden", !hasCam);

  const gk = `${s.config.rows}x${s.config.cols}:${JSON.stringify(s.config.walls || [])}`;
  if (gk !== gridKey) { gridKey = gk; buildMaze(s.config); }

  const locked = s.phase === "locked";
  $("lock-screen").classList.toggle("hidden", !locked);
  $("play-screen").classList.toggle("hidden", locked);
  $("win-overlay").classList.toggle("hidden", s.phase !== "won");
  $("mock-panel").classList.toggle("hidden", s.mode !== "mock");

  if (locked) {
    carAngle = null;
    prevCell = null;
    autoSpline = null;
    trailNodes = [];
    visitedCells = [];
  } else {
    layoutWalls();
    placeCar(s);
  }

  const [text, cls] = visionText(s);
  const banner = $("status-banner");
  banner.textContent = text || "\u00a0";
  banner.className = "status " + cls;

  const orb = $("orb");
  const orbCard = $("orb-card");
  const orbBtn = $("orb-toggle-btn");
  orb.textContent = s.orb === null ? "ORB · UNKNOWN"
                  : s.orb ? "BIO-ORB · ACTIVE" : "BIO-ORB · INACTIVE";
  orb.className = "orb " + (s.orb === null ? "unknown" : s.orb ? "on" : "off");
  if (orbCard) orbCard.classList.toggle("orb-off", s.orb === false);
  if (orbBtn) {
    const isOn = s.orb === true;
    orbBtn.textContent = isOn ? "ORB ON · TURN OFF" : "ORB OFF · TURN ON";
    orbBtn.className = "orb-toggle " + (isOn ? "on" : "off");
    orbBtn.disabled = !linkOk;
  }

  const canDrive = linkOk && !BLOCKED_STATES.has(s.state_name) && !s.moving;
  document.querySelectorAll(".dpad button").forEach((b) => { b.disabled = !canDrive; });

  const limitWon = s.phase === "won" || s.state_name === "WON";
  $("reset-btn").classList.toggle("hidden", !limitWon);
  $("reset-btn").disabled = !linkOk || !limitWon || !!s.moving;
  $("normal-reset-btn").disabled = !linkOk;
  $("win-reset").disabled = !linkOk || !!s.moving;
  $("win-normal-reset").disabled = !linkOk;
  $("start-btn").disabled = !linkOk;

  if (typeof s.trim_left === "number") $("trim-l-val").textContent = String(s.trim_left);
  if (typeof s.trim_right === "number") $("trim-r-val").textContent = String(s.trim_right);
  if (typeof s.pivot_left_ms === "number") $("trim-pl-val").textContent = `${s.pivot_left_ms}ms`;
  if (typeof s.pivot_right_ms === "number") $("trim-pr-val").textContent = `${s.pivot_right_ms}ms`;
  ["trim-l-dec", "trim-l-inc", "trim-r-dec", "trim-r-inc",
   "trim-pl-dec", "trim-pl-inc", "trim-pr-dec", "trim-pr-inc"].forEach((id) => {
    const el = $(id);
    if (el) el.disabled = !linkOk;
  });

  $("wheel").classList.toggle("moving", !!s.moving);
  if (!wheelTimer || !$("wheel").className.baseVal.match(/turn|slight|throttle|reverse/)) {
    idleWheelScreen();
  }

  const atEnd = s.phase === "won" || s.state_name === "REWARD_SEQUENCE" || s.state_name === "WON";
  if (atEnd && !winSpoken) {
    winSpoken = true;
    sfxWin();
    speak("You reached the end!");
  } else if (!atEnd) {
    winSpoken = false;
  }

  if (s.message_seq !== lastSeq) {
    lastSeq = s.message_seq;
    if (s.message && s.message.indexOf("CODE INVALID") !== -1) sfxInvalidCode();
    if (s.phase !== "won") showToast(s.message);
  }
}

/* -------------------------------------------------------- live connection */
function startPolling() {
  if (pollTimer) return;
  pollTimer = setInterval(async () => {
    try { render(await (await fetch("/api/state")).json()); } catch (e) { /* retry */ }
  }, 500);
}
function stopPolling() { clearInterval(pollTimer); pollTimer = null; }

function connectStream() {
  const es = new EventSource("/api/stream");
  es.onmessage = (e) => { stopPolling(); render(JSON.parse(e.data)); };
  es.onerror = () => {
    $("link").textContent = "link: lost";
    $("link").className = "badge bad";
    startPolling();
  };
}

/* -------------------------------------------------------------------- init */
function init() {
  buildKeypad();
  renderCode();

  $("start-btn").addEventListener("click", submitCode);
  document.querySelectorAll(".dpad button").forEach((b) =>
    b.addEventListener("click", () => drive(b.dataset.dir))
  );
  // Clickable steering wheel paddle shifters (- = left, + = right)
  $("paddle-l").addEventListener("click", () => drive("left"));
  $("paddle-r").addEventListener("click", () => drive("right"));

  // UI Biometric Orb ON / OFF toggle button (replaces flaky touch wire while keeping physical orb driver intact)
  const toggleUiOrb = () => {
    const linkOk = st && (st.link === "connected" || st.link === "mock");
    if (!linkOk) return;
    const nextOn = !(st && st.orb === true);
    sfxOrb(nextOn);
    speak(nextOn ? "Orb activated" : "Orb deactivated");
    post("/api/orb", { on: nextOn });
  };
  const orbBtn = $("orb-toggle-btn");
  if (orbBtn) {
    orbBtn.addEventListener("click", toggleUiOrb);
  }

  // Synthesized Cockpit Audio FX mute/unmute toggle
  const sfxBtn = $("sfx-btn");
  if (sfxBtn) {
    sfxBtn.addEventListener("click", () => {
      sfxOn = !sfxOn;
      if (!sfxOn && "speechSynthesis" in window) {
        try { window.speechSynthesis.cancel(); } catch (e) {}
      }
      sfxBtn.textContent = sfxOn ? "🔊 sfx: on" : "🔇 sfx: off";
      sfxBtn.classList.toggle("ok", sfxOn);
      if (sfxOn) sfxKeyTap();
    });
  }

  // Completely Isolated PS4 / PS5 / Xbox Gamepad Controller Mode (inactive until button toggled ON)
  const gpBtn = $("gamepad-btn");
  const gpBar = $("gamepad-bar");
  const gpStatus = $("gamepad-status");
  const btnPressed = (b) => !!(b && (typeof b === "object" ? b.pressed || b.value > 0.5 : b > 0.5));

  const stopGamepadLoop = () => {
    if (gamepadRaf) { cancelAnimationFrame(gamepadRaf); gamepadRaf = null; }
    gpPrevButtons = {};
    gpStickLatched = false;
  };

  const pollGamepad = () => {
    if (!gamepadEnabled) { stopGamepadLoop(); return; }
    try {
      const pads = (navigator.getGamepads ? navigator.getGamepads() : []) || [];
      let pad = null;
      for (let i = 0; i < pads.length; i++) {
        if (pads[i] && pads[i].connected) { pad = pads[i]; break; }
      }
      if (!pad) {
        if (gpStatus) {
          gpStatus.textContent = "🎮 Waiting for controller (press any button)…";
          gpStatus.classList.remove("ready");
        }
      } else {
        if (gpStatus) {
          const shortName = (pad.id || "Controller").split("(")[0].trim().slice(0, 28) || "Controller";
          gpStatus.textContent = `🎮 ${shortName} · READY`;
          gpStatus.classList.add("ready");
        }
        const edge = (idx) => {
          const now = btnPressed(pad.buttons[idx]);
          const was = !!gpPrevButtons[idx];
          gpPrevButtons[idx] = now;
          return now && !was;
        };

        if (st && st.phase === "play") {
          // X (Cross = buttons[0], plus Xbox X = buttons[2]) -> Toggle Biometric Orb ON / OFF
          const xOrb = edge(0) || (/xbox|xinput/i.test(pad.id || "") && edge(2));
          if (xOrb) toggleUiOrb();

          // L1 (buttons[4]) -> Slight Left (~15%), R1 (buttons[5]) -> Slight Right (~15%)
          if (edge(4)) drive("slight_left");
          else if (edge(5)) drive("slight_right");

          // Analog Thumbstick (Left stick axes[0..1], or Right stick axes[2..3]) -> 4 main directions
          let ax = (pad.axes && pad.axes.length >= 2) ? pad.axes[0] : 0;
          let ay = (pad.axes && pad.axes.length >= 2) ? pad.axes[1] : 0;
          if (Math.abs(ax) < 0.25 && Math.abs(ay) < 0.25 && pad.axes && pad.axes.length >= 4) {
            ax = pad.axes[2];
            ay = pad.axes[3];
          }
          const DEAD_HI = 0.58;
          const DEAD_LO = 0.28;
          if (Math.abs(ax) < DEAD_LO && Math.abs(ay) < DEAD_LO) {
            gpStickLatched = false;
          } else if (!gpStickLatched && (Math.abs(ax) >= DEAD_HI || Math.abs(ay) >= DEAD_HI)) {
            gpStickLatched = true;
            if (Math.abs(ay) >= Math.abs(ax)) {
              drive(ay < 0 ? "up" : "down");
            } else {
              drive(ax < 0 ? "left" : "right");
            }
          }

          // Also support D-Pad directional buttons (12=Up, 13=Down, 14=Left, 15=Right)
          if (edge(12)) drive("up");
          else if (edge(13)) drive("down");
          else if (edge(14)) drive("left");
          else if (edge(15)) drive("right");
        } else {
          // Keep button edge states synced while locked/won so enabling mid-press never misfires
          [0, 2, 4, 5, 12, 13, 14, 15].forEach((idx) => {
            gpPrevButtons[idx] = btnPressed(pad.buttons[idx]);
          });
        }
      }
    } catch (e) { /* completely isolated from core UI */ }
    gamepadRaf = requestAnimationFrame(pollGamepad);
  };

  if (gpBtn) {
    gpBtn.addEventListener("click", () => {
      gamepadEnabled = !gamepadEnabled;
      gpBtn.textContent = gamepadEnabled ? "🎮 controller: on" : "🎮 controller: off";
      gpBtn.classList.toggle("ok", gamepadEnabled);
      if (gpBar) gpBar.classList.toggle("hidden", !gamepadEnabled);
      sfxKeyTap();
      if (gamepadEnabled) {
        gpPrevButtons = {};
        gpStickLatched = true; // require centered stick before first move
        pollGamepad();
      } else {
        stopGamepadLoop();
      }
    });
  }

  // Headlight Halo Beams toggle
  $("beams-btn").addEventListener("click", () => {
    beamsOn = !beamsOn;
    const hb = $("headlight-beams");
    if (hb) hb.setAttribute("opacity", beamsOn ? "0.95" : "0");
    $("beams-btn").textContent = `💡 Halo Beams: ${beamsOn ? "ON" : "OFF"}`;
  });

  // Inline PiP Live OpenCV Camera Drawer toggle
  $("pip-btn").addEventListener("click", () => {
    pipOpen = !pipOpen;
    const drawer = $("pip-drawer"), img = $("pip-img");
    drawer.classList.toggle("hidden", !pipOpen);
    img.src = pipOpen ? "/video_feed" : "";
    $("pip-btn").textContent = pipOpen ? "hide cam hud" : "live cam hud";
  });

  const triggerAutoReset = () => {
    if (st && st.config) {
      const cellPath = visitedCells.length > 1
        ? visitedCells.slice().reverse()
        : [[0, 0], [1, 0], [2, 0], [2, 1]];
      const pts = cellPath
        .map(([r, c]) => cellCenterCanvas(r, c))
        .filter(Boolean);
      if (pts.length > 1) autoSpline = pts;
    }
    speak("Returning to start");
    post("/api/auto_reset");
  };
  const triggerNormalReset = () => {
    autoSpline = null;
    speak("Returning to keypad");
    post("/api/reset");
  };
  $("reset-btn").addEventListener("click", triggerAutoReset);
  $("win-reset").addEventListener("click", triggerAutoReset);
  $("normal-reset-btn").addEventListener("click", triggerNormalReset);
  $("win-normal-reset").addEventListener("click", triggerNormalReset);

  const nudgeTrim = (dLeft, dRight, dPivL = 0, dPivR = 0) => {
    const curL  = (st && typeof st.trim_left === "number") ? st.trim_left : 195;
    const curR  = (st && typeof st.trim_right === "number") ? st.trim_right : 215;
    const curPL = (st && typeof st.pivot_left_ms === "number") ? st.pivot_left_ms : 950;
    const curPR = (st && typeof st.pivot_right_ms === "number") ? st.pivot_right_ms : 750;
    const nextL  = Math.max(0, Math.min(255, curL + dLeft));
    const nextR  = Math.max(0, Math.min(255, curR + dRight));
    const nextPL = Math.max(150, Math.min(3000, curPL + dPivL));
    const nextPR = Math.max(150, Math.min(3000, curPR + dPivR));
    $("trim-l-val").textContent = String(nextL);
    $("trim-r-val").textContent = String(nextR);
    $("trim-pl-val").textContent = `${nextPL}ms`;
    $("trim-pr-val").textContent = `${nextPR}ms`;
    post("/api/trim", { left: nextL, right: nextR, pivot_left_ms: nextPL, pivot_right_ms: nextPR });
  };
  $("trim-l-dec").addEventListener("click", () => nudgeTrim(-5, 0, 0, 0));
  $("trim-l-inc").addEventListener("click", () => nudgeTrim(5, 0, 0, 0));
  $("trim-r-dec").addEventListener("click", () => nudgeTrim(0, -5, 0, 0));
  $("trim-r-inc").addEventListener("click", () => nudgeTrim(0, 5, 0, 0));
  $("trim-pl-dec").addEventListener("click", () => nudgeTrim(0, 0, -50, 0));
  $("trim-pl-inc").addEventListener("click", () => nudgeTrim(0, 0, 50, 0));
  $("trim-pr-dec").addEventListener("click", () => nudgeTrim(0, 0, 0, -50));
  $("trim-pr-inc").addEventListener("click", () => nudgeTrim(0, 0, 0, 50));

  $("m-orb-on").addEventListener("click", () => post("/api/mock/orb", { on: true }));
  $("m-orb-off").addEventListener("click", () => post("/api/mock/orb", { on: false }));
  $("m-slip").addEventListener("click", () => post("/api/mock/slip"));
  $("m-hide").addEventListener("click", () => post("/api/mock/marker", { visible: false }));
  $("m-show").addEventListener("click", () => post("/api/mock/marker", { visible: true }));
  $("m-win").addEventListener("click", () => post("/api/mock/win"));

  document.addEventListener("keydown", (e) => {
    if (!st) return;
    if (st.phase === "locked") {
      if (/^[0-9]$/.test(e.key)) pressKey(e.key);
      else if (e.key === "Backspace") pressKey("⌫");
      else if (e.key === "Enter") submitCode();
    } else if (st.phase === "play" && KEY_TO_DIR[e.key]) {
      e.preventDefault();
      if (!e.repeat) drive(KEY_TO_DIR[e.key]);
    }
  });

  window.addEventListener("resize", () => {
    if (st && st.phase !== "locked") { layoutWalls(); placeCar(st); }
  });

  requestAnimationFrame(renderFXLoop);
  fetch("/api/state").then((r) => r.json()).then(render).catch(() => {});
  connectStream();
  startPolling();
}

init();
