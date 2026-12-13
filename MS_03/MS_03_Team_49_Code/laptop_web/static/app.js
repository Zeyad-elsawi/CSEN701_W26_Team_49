"use strict";
/* Logic Grid Car UI (Silver Arrows theme).
 * All server text is inserted with textContent (no innerHTML). */

const $ = (id) => document.getElementById(id);
const BLOCKED_STATES = new Set(["MOVING_STEP", "WAIT_VISION", "DESYNC_PAUSE",
                                "MARKER_LOST", "REWARD_SEQUENCE", "WON"]);
const KEY_TO_DIR = { ArrowUp: "up", ArrowDown: "down", ArrowLeft: "left", ArrowRight: "right" };

let st = null;            // last snapshot from server
let code = "";            // keypad buffer
let gridKey = "";         // rows x cols currently rendered
let lastSeq = -1;
let toastTimer = null;
let pollTimer = null;
let carAngle = null;      // cumulative rotation (avoids 270 -> 0 spinning the long way)
let wheelTimer = null;
let ledTimers = [];
let winSpoken = false;

const DIR_VOICE = {
  up: "Moving forward",
  down: "Moving backward",
  left: "Moving left",
  right: "Moving right",
};

function speak(text) {
  if (!("speechSynthesis" in window) || !text) return;
  try {
    window.speechSynthesis.cancel();
    const u = new SpeechSynthesisUtterance(text);
    u.rate = 1.05;
    u.volume = 1.0;
    window.speechSynthesis.speak(u);
  } catch (e) { /* ignore if speech API blocked */ }
}

/* ----------------------------------------------------------------- helpers */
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
  if (!text) { t.classList.add("hidden"); return; }
  t.textContent = text;
  t.classList.remove("hidden");
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => t.classList.add("hidden"), ms);
}

/* ------------------------------------------------------------------ keypad */
function renderCode() {
  $("code-display").textContent = (code + "----").slice(0, 4).split("").join(" ");
}

function buildKeypad() {
  const pad = $("keypad");
  ["1","2","3","4","5","6","7","8","9","C","0","⌫"].forEach((k) => {
    const b = document.createElement("button");
    b.textContent = k;
    b.addEventListener("click", () => pressKey(k));
    pad.appendChild(b);
  });
}

function pressKey(k) {
  if (k === "C") code = "";
  else if (k === "⌫") code = code.slice(0, -1);
  else if (code.length < 4) code += k;
  renderCode();
}

async function submitCode() {
  if (code.length !== 4) { showToast("Enter 4 digits first", 2000); return; }
  const ok = await post("/api/key", { code });
  if (ok) { code = ""; renderCode(); }
}

/* ---------------------------------------------------------- steering wheel */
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

/* Animate the wheel for one of the 4 buttons. */
function wheelAction(dir) {
  const w = $("wheel");
  clearTimeout(wheelTimer);
  clearLeds();
  w.classList.remove("turn-left", "turn-right", "throttle", "reverse");
  void w.getBoundingClientRect();           // restart CSS animations

  const all = leds();
  if (dir === "left" || dir === "right") {
    w.classList.add(dir === "left" ? "turn-left" : "turn-right");
    setWheelScreen(dir === "left" ? "◀" : "▶", dir === "left" ? "TURN LEFT" : "TURN RIGHT");
    // light LEDs from the turning side
    const order = dir === "left" ? all : all.slice().reverse();
    order.slice(0, 4).forEach((l, i) => ledTimers.push(setTimeout(() => l.classList.add("on"), i * 60)));
  } else if (dir === "up") {
    w.classList.add("throttle");
    setWheelScreen("1", "THROTTLE");
    // shift lights sweep up to the limiter, then flash
    all.forEach((l, i) => ledTimers.push(setTimeout(() => l.classList.add("on"), i * 55)));
    ledTimers.push(setTimeout(() => all.forEach((l) => l.classList.remove("on")), 700));
    ledTimers.push(setTimeout(() => all.forEach((l) => l.classList.add("on")), 800));
  } else if (dir === "down") {
    w.classList.add("reverse");
    setWheelScreen("R", "REVERSE");
    const reds = all.filter((l) => l.classList.contains("r"));
    [0, 250, 500].forEach((t) => {
      ledTimers.push(setTimeout(() => reds.forEach((l) => l.classList.add("on")), t));
      ledTimers.push(setTimeout(() => reds.forEach((l) => l.classList.remove("on")), t + 150));
    });
  }

  wheelTimer = setTimeout(() => {
    w.classList.remove("turn-left", "turn-right", "throttle", "reverse");
    clearLeds();
    idleWheelScreen();
  }, 1000);
}

function idleWheelScreen() {
  if (!st) { setWheelScreen("N", "READY"); return; }
  const label = st.state_name === "READY" ? "READY" : st.state_name.replace(/_/g, " ");
  setWheelScreen(st.state_name === "MOVING_STEP" ? "•" : "N", label.slice(0, 14));
}

function flashButton(dir) {
  const b = document.querySelector(`.dpad button[data-dir="${dir}"]`);
  if (!b) return;
  b.classList.add("pressed");
  setTimeout(() => b.classList.remove("pressed"), 220);
}

const HEADING_DELTA = [[-1, 0], [0, 1], [1, 0], [0, -1]]; // N, E, S, W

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
  if (nr < 0 || nr >= s.config.rows || nc < 0 || nc >= s.config.cols) return "edge";
  if (hasWallBetween(s.config, s.row, s.col, nr, nc)) return "wall";
  return null;
}

function drive(dir) {
  const b = document.querySelector(`.dpad button[data-dir="${dir}"]`);
  if (!b || b.disabled) return;
  flashButton(dir);
  const blocked = st && st.orb !== false ? checkBlockedMove(st, dir) : null;
  if (blocked) {
    flashWalls();
    speak(blocked === "wall" ? "Wall ahead, blocked" : "Boundary ahead, blocked");
    post("/api/move", { dir });
    return;
  }
  wheelAction(dir);
  if (!st || st.orb !== false) speak(DIR_VOICE[dir]);
  post("/api/move", { dir });
}

/* -------------------------------------------------------------------- maze */
function buildMaze(cfg) {
  const maze = $("maze");
  const car = $("car");
  maze.querySelectorAll(".cell").forEach((c) => c.remove());
  maze.style.gridTemplateColumns = `repeat(${cfg.cols}, 1fr)`;
  maze.classList.toggle("portrait", cfg.rows > cfg.cols);
  maze.querySelectorAll(".wall-bar, .aruco").forEach((e) => e.remove());
  for (let r = 0; r < cfg.rows; r++) {
    for (let c = 0; c < cfg.cols; c++) {
      const cell = document.createElement("div");
      cell.className = "cell";
      if (r === cfg.start[0] && c === cfg.start[1]) { cell.classList.add("start"); cell.textContent = "START"; }
      if (r === cfg.end[0] && c === cfg.end[1]) { cell.classList.add("end"); cell.textContent = "REWARD"; }
      const id = document.createElement("span");
      id.className = "cell-id";
      id.textContent = `r${r}c${c}`;
      cell.appendChild(id);
      maze.insertBefore(cell, car);
    }
  }
  // physical foam walls, drawn as bars on the shared cell border (positioned in layoutWalls)
  (cfg.walls || []).forEach((w) => {
    const bar = document.createElement("div");
    const vertical = w[0][0] === w[1][0];          // same row -> wall is a vertical line
    bar.className = "wall-bar " + (vertical ? "v" : "h");
    bar.dataset.a = w[0].join(",");
    bar.dataset.b = w[1].join(",");
    maze.insertBefore(bar, car);
  });
  // ArUco corner tags (TL, TR, BR, BL)
  [["tl", 4], ["tr", 3], ["br", 1], ["bl", 2]].forEach(([pos, id]) => {
    const t = document.createElement("div");
    t.className = "aruco " + pos;
    t.textContent = id;
    maze.insertBefore(t, car);
  });
}

function layoutWalls() {
  const maze = $("maze");
  if (!st || !st.config) return;
  const cols = st.config.cols;
  const cells = maze.querySelectorAll(".cell");
  const T = 10;                                    // wall thickness (px)
  maze.querySelectorAll(".wall-bar").forEach((bar) => {
    const [r1, c1] = bar.dataset.a.split(",").map(Number);
    const [r2, c2] = bar.dataset.b.split(",").map(Number);
    const a = cells[r1 * cols + c1];
    const b = cells[r2 * cols + c2];
    if (!a || !b) return;
    if (r1 === r2) {                                 // vertical bar between side-by-side cells
      const x = (Math.max(a.offsetLeft, b.offsetLeft) + Math.min(a.offsetLeft, b.offsetLeft) + a.offsetWidth) / 2;
      bar.style.left = `${x - T / 2}px`;
      bar.style.top = `${a.offsetTop}px`;
      bar.style.width = `${T}px`;
      bar.style.height = `${a.offsetHeight}px`;
    } else {                                         // horizontal bar between stacked cells
      const y = (Math.max(a.offsetTop, b.offsetTop) + Math.min(a.offsetTop, b.offsetTop) + a.offsetHeight) / 2;
      bar.style.left = `${a.offsetLeft}px`;
      bar.style.top = `${y - T / 2}px`;
      bar.style.width = `${a.offsetWidth}px`;
      bar.style.height = `${T}px`;
    }
  });
}

function flashWalls() {
  document.querySelectorAll(".wall-bar").forEach((b) => {
    b.classList.remove("hit");
    void b.offsetWidth;
    b.classList.add("hit");
  });
}

function placeCar(s) {
  const car = $("car");
  const maze = $("maze");
  const cells = maze.querySelectorAll(".cell");
  const idx = s.row * s.config.cols + s.col;
  const cell = cells[idx];
  if (cell) {                      // align exactly to the cell (accounts for gaps)
    car.style.left = `${cell.offsetLeft}px`;
    car.style.top = `${cell.offsetTop}px`;
    car.style.width = `${cell.offsetWidth}px`;
    car.style.height = `${cell.offsetHeight}px`;
  }
  const target = (s.heading || 0) * 90;
  if (carAngle === null) carAngle = target;
  else {
    let delta = ((target - carAngle) % 360 + 540) % 360 - 180;   // shortest turn
    carAngle += delta;
  }
  $("car-svg").style.transform = `rotate(${carAngle}deg)`;
  car.classList.toggle("driving", !!s.moving);
}

/* ------------------------------------------------------------------ render */
function visionText(s) {
  if (s.state_name === "DESYNC_PAUSE") return ["DESYNC DETECTED", "desync"];
  if (s.state_name === "MARKER_LOST") return ["car NOT VISIBLE", "lost"];
  if (s.vision === "DESYNC") return ["DESYNC DETECTED", "desync"];
  if (s.vision === "NOT_VISIBLE") return ["car NOT VISIBLE", "lost"];
  if (s.vision === "SYNCED") return ["SYNCED", "synced"];
  return ["", ""];
}

function render(s) {
  st = s;
  const linkOk = s.link === "connected" || s.link === "mock";

  const link = $("link");
  link.textContent = "link: " + s.link;
  link.className = "badge " + (linkOk ? "ok" : "bad");
  $("state").textContent = "state: " + s.state_name;
  const vs = $("vision-src");
  vs.textContent = "vision: " + s.vision_source;
  vs.classList.remove("hidden");
  const camTab = $("cam-tab");
  if (camTab) camTab.classList.toggle("hidden", s.vision_source !== "camera");

  const gk = `${s.config.rows}x${s.config.cols}:${JSON.stringify(s.config.walls || [])}`;
  if (gk !== gridKey) { gridKey = gk; buildMaze(s.config); }

  const locked = s.phase === "locked";
  $("lock-screen").classList.toggle("hidden", !locked);
  $("play-screen").classList.toggle("hidden", locked);
  $("win-overlay").classList.toggle("hidden", s.phase !== "won");
  $("mock-panel").classList.toggle("hidden", s.mode !== "mock");

  if (!locked) { placeCar(s); layoutWalls(); }

  const [text, cls] = visionText(s);
  const banner = $("status-banner");
  banner.textContent = text || "\u00a0";
  banner.className = "status " + cls;

  const orb = $("orb");
  orb.textContent = s.orb === null ? "ORB · UNKNOWN"
                  : s.orb ? "ORB · ACTIVE" : "ORB · INACTIVE";
  orb.className = "orb " + (s.orb === null ? "unknown" : s.orb ? "on" : "off");

  const canDrive = linkOk && !BLOCKED_STATES.has(s.state_name) && !s.moving;
  document.querySelectorAll(".dpad button").forEach((b) => { b.disabled = !canDrive; });
  const atReward = (s.row === s.config.end[0] && s.col === s.config.end[1])
                || s.phase === "won" || s.state_name === "WON";
  $("reset-btn").disabled = !linkOk || !atReward || !!s.moving || s.state_name === "REWARD_SEQUENCE";
  $("win-reset").disabled = !linkOk || !!s.moving;
  $("start-btn").disabled = !linkOk;
  if (locked) carAngle = null;

  $("wheel").classList.toggle("moving", !!s.moving);
  if (!wheelTimer || !$("wheel").className.baseVal.match(/turn|throttle|reverse/)) idleWheelScreen();

  const atEnd = s.phase === "won" || s.state_name === "REWARD_SEQUENCE" || s.state_name === "WON";
  if (atEnd && !winSpoken) {
    winSpoken = true;
    speak("You reached the end!");
  } else if (!atEnd) {
    winSpoken = false;
  }

  if (s.message_seq !== lastSeq) {
    lastSeq = s.message_seq;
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
  es.onerror = () => { $("link").textContent = "link: lost"; $("link").className = "badge bad"; startPolling(); };
}

/* -------------------------------------------------------------------- init */
function init() {
  buildKeypad();
  renderCode();
  $("start-btn").addEventListener("click", submitCode);
  document.querySelectorAll(".dpad button").forEach((b) =>
    b.addEventListener("click", () => drive(b.dataset.dir)));
  const triggerAutoReset = () => {
    speak("Returning to start");
    post("/api/auto_reset");
  };
  $("reset-btn").addEventListener("click", triggerAutoReset);
  $("win-reset").addEventListener("click", triggerAutoReset);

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
  window.addEventListener("resize", () => { if (st && st.phase !== "locked") { placeCar(st); layoutWalls(); } });

  fetch("/api/state").then((r) => r.json()).then(render).catch(() => {});
  connectStream();
  startPolling();   // stopped as soon as the first SSE message arrives
}

init();
