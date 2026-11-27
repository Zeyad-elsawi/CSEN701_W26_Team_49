#!/usr/bin/env python3
"""
Rate Monotonic schedulability + stack justification for MS_03 Team 49 (Member 6).

Implements both tests from Tutorial 7:
  Test 1  Utilization bound      U = sum(e_i/p_i) <= n(2^(1/n) - 1)
  Test 2  Time-demand analysis   w_i(t) = e_i + B_i + sum_{k<i} ceil(t/p_k) e_k  <= t
          at critical instants t <= p_i  (plus exact response time R_i by iteration)
B_i is the worst-case blocking from lower-priority tasks holding a mutex that
task i needs (priority inheritance bounds it to one critical section).

Usage
  python tasks/rm_analysis.py                    # design estimates (markdown to stdout)
  python tasks/rm_analysis.py --log serial.txt   # use measured WCET / stack from "# STATS" lines

To capture serial.txt: run the firmware with RTOS_STATS_ENABLE=1, exercise every
phase (keypad, moves, desync, lost marker, win, reset) for a few minutes, and save
the monitor output. The LAST stats table in the log is used (WCET = max ever).
"""
from __future__ import annotations

import argparse
import math
import re
import sys
from dataclasses import dataclass, replace
from fractions import Fraction

# ---------------------------------------------------------------------------
# Task set (times in ms). Keep in sync with app/config.h + tasks/rtos_objects.h
# ---------------------------------------------------------------------------
@dataclass(frozen=True)
class Task:
    name: str           # FreeRTOS task name (matches STATS output)
    prio: int           # FreeRTOS priority (larger = higher)
    p: float            # period or minimum inter-arrival time (ms) = deadline
    e: float            # worst-case execution time (ms)
    b: float            # worst-case blocking (ms)
    stack: int          # allocated stack (words)
    kind: str           # periodic / sporadic
    why_p: str          # justification of period / arrival model
    why_stack: str      # justification of stack size

USB_CS_MS = 1.0  # longest xUsbTxMutex critical section: one <=96-char line into the USB CDC FIFO

TASKS: list[Task] = [
    Task("Tmr Svc", 7, 1000, 0.05, 0.0, 512, "sporadic",
         "Shortest software timer = DESYNC_PAUSE_MS (1 s); callback = 1 xQueueSend",
         "Callbacks only build a sys_event_t (12 B) and post it; 512 w covers FPU context + margin"),
    Task("motor", 6, 10, 1.0, USB_CS_MS, 512, "periodic while moving",
         "MOTOR_TICK_MS: abort (orb lost / limit / reset) must stop wheels within 10 ms",
         "motor_cmd_t + car_drive()/car_stop() + optional rtos_debug_printf (vsnprintf ~0.5 KB)"),
    Task("sensor", 5, 20, 1.0, USB_CS_MS, 384, "periodic",
         "SENSOR_PERIOD_MS: 2-sample debounce in drivers -> 40 ms edge latency, well under human reaction",
         "3 *_sample() calls + one sys_event_t on stack; no printf in the hot path"),
    Task("comm", 4, 20, 2.0, USB_CS_MS, 1024, "periodic",
         "COMM_PERIOD_MS: 115200 baud = 11.5 B/ms, 20 ms * 11.5 = 230 B per poll << USB FIFO",
         "printf/fputs to USB CDC + 64 B RX line + 64 B tx_msg_t + protocol_parse_line; Tutorial 7: 1024 for printf"),
    Task("supervisor", 3, 20, 2.0, USB_CS_MS, 768, "sporadic",
         "Event-driven; events are produced by 20 ms tasks so a 20 ms min inter-arrival is assumed (pessimistic)",
         "sm_actions_t (~0.3 KB: motor+feedback+display+several tx_msg_t) + snprintf in protocol_fmt_*"),
    Task("feedback", 2, 50, 0.5, USB_CS_MS, 384, "sporadic",
         "Commands follow orb edges (>= 40 ms debounce) or reward steps; 50 ms min inter-arrival",
         "feedback_cmd_t (8 B) + GPIO/PWM writes only"),
    Task("display", 1, 500, 44.0, USB_CS_MS, 512, "periodic",
         "DISPLAY_PERIOD_MS: humans read an LCD at ~2 Hz; e = 2 changed rows x 22 ms I2C (counted as CPU)",
         "display_msg_t (34 B) + lcd_update_line() + i2c_write_timeout_us frames"),
    Task("stats", 1, 5000, 5.0, 0.0, 512, "periodic (measurement build only)",
         "RTOS_STATS_PERIOD_MS; removed with RTOS_STATS_ENABLE=0",
         "uxTaskGetSystemState array is heap-allocated; vsnprintf line buffer is static"),
]
IDLE_STACK = 256

# ---------------------------------------------------------------------------
STATS_ROW = re.compile(
    r"^#\s+(?P<name>.+?)\s+(?P<prio>\d+)\s+(?P<free>\d+)\s+(?P<cpu>[\d.]+)\s+"
    r"(?P<wcet>\d+)\s+(?P<avg>\d+)\s+(?P<jobs>\d+)\s*$")


def load_measurements(path: str) -> dict[str, dict]:
    """Return {task_name: {free, wcet_us, jobs, cpu}} from the LAST stats table."""
    tables: list[dict[str, dict]] = []
    current: dict[str, dict] | None = None
    with open(path, encoding="utf-8", errors="replace") as fh:
        for raw in fh:
            line = raw.rstrip()
            if line.startswith("# STATS"):
                current = {}
                tables.append(current)
                continue
            m = STATS_ROW.match(line)
            if m and current is not None:
                current[m["name"].strip()] = {
                    "free": int(m["free"]), "wcet_us": int(m["wcet"]),
                    "jobs": int(m["jobs"]), "cpu": float(m["cpu"])}
    if not tables:
        sys.exit(f"no '# STATS' tables found in {path}")
    return tables[-1]


def rm_bound(n: int) -> float:
    return n * (2 ** (1 / n) - 1)


def time_demand(task: Task, higher: list[Task]) -> tuple[list[tuple[float, float]], float | None]:
    """Tutorial 7 Test 2. Returns (checks at critical instants, exact response time)."""
    instants = sorted({k * h.p for h in higher
                       for k in range(1, int(task.p // h.p) + 1)} | {task.p})
    checks = []
    for t in instants:
        w = task.e + task.b + sum(math.ceil(t / h.p) * h.e for h in higher)
        checks.append((t, w))
    # exact response time: R = e + B + sum ceil(R/p_k) e_k  (fixed-point iteration)
    r = task.e + task.b + sum(h.e for h in higher)
    for _ in range(1000):
        nxt = task.e + task.b + sum(math.ceil(r / h.p - 1e-9) * h.e for h in higher)
        if abs(nxt - r) < 1e-9:
            return checks, r
        if nxt > task.p:
            return checks, None
        r = nxt
    return checks, None


def fmt(x: float) -> str:
    return f"{x:g}"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--log", help="serial capture containing '# STATS' tables")
    args = ap.parse_args()

    tasks = sorted(TASKS, key=lambda t: -t.prio)
    measured: dict[str, dict] = {}
    if args.log:
        measured = load_measurements(args.log)
        upd = []
        for t in tasks:
            m = measured.get(t.name)
            if m and m["jobs"] > 0:
                t = replace(t, e=max(m["wcet_us"] / 1000.0, 0.001))
            upd.append(t)
        tasks = upd

    src = f"measured (`{args.log}`)" if args.log else "design estimates"
    print(f"### RM task set — e_i from {src}\n")
    print("| Task | Prio | Type | p_i (ms) | e_i (ms) | B_i (ms) | e_i/p_i |")
    print("|---|---:|---|---:|---:|---:|---:|")
    u = 0.0
    for t in tasks:
        u += t.e / t.p
        print(f"| `{t.name}` | {t.prio} | {t.kind} | {fmt(t.p)} | {fmt(round(t.e, 3))} | "
              f"{fmt(t.b)} | {t.e / t.p:.4f} |")
    n = len(tasks)
    bound = rm_bound(n)
    ok1 = u <= bound
    print(f"\n**Test 1 (utilization bound):** U = {u:.4f}, bound n(2^(1/n)-1) for n = {n} is "
          f"{bound:.4f} -> {'U <= bound: schedulable' if ok1 else 'bound inconclusive, use Test 2'}.\n")

    print("**Test 2 (time-demand analysis, including blocking B_i):**\n")
    print("| Task | First critical instant t with w_i(t) <= t | w_i(t) | Exact R_i (ms) | Deadline p_i | Result |")
    print("|---|---:|---:|---:|---:|---|")
    all_ok = True
    for i, t in enumerate(tasks):
        # Equal-priority tasks time-slice with each other, so count them as
        # interference too (pessimistic, safe).
        higher = [h for j, h in enumerate(tasks) if j != i and h.prio >= t.prio]
        checks, r = time_demand(t, higher)
        hit = next(((ti, w) for ti, w in checks if w <= ti), None)
        ok = hit is not None
        all_ok &= ok
        print(f"| `{t.name}` | {fmt(hit[0]) if hit else '-'} | {fmt(round(hit[1], 3)) if hit else '-'} | "
              f"{fmt(round(r, 3)) if r is not None else '> p_i'} | {fmt(t.p)} | "
              f"{'schedulable' if ok else 'MISSES DEADLINE'} |")
    print(f"\n**Verdict:** {'all tasks meet their deadlines under RM' if all_ok else 'NOT schedulable — fix e_i / p_i'}.\n")

    print("### Stack sizes (words of 4 bytes)\n")
    hdr = "| Task | Allocated | Justification |"
    sep = "|---|---:|---|"
    if measured:
        hdr = "| Task | Allocated | Min free (HWM) | Peak used | Used % | Verdict | Justification |"
        sep = "|---|---:|---:|---:|---:|---|---|"
    print(hdr)
    print(sep)
    for t in tasks:
        if measured and t.name in measured:
            free = measured[t.name]["free"]
            used = t.stack - free
            pct = 100.0 * used / t.stack
            verdict = "OK (>= 25 % free)" if free >= t.stack / 4 else "INCREASE"
            print(f"| `{t.name}` | {t.stack} | {free} | {used} | {pct:.0f} % | {verdict} | {t.why_stack} |")
        elif measured:
            print(f"| `{t.name}` | {t.stack} | n/a | n/a | n/a | not running | {t.why_stack} |")
        else:
            print(f"| `{t.name}` | {t.stack} | {t.why_stack} |")
    total = sum(t.stack for t in tasks) + IDLE_STACK
    print(f"\nTotal task stacks incl. IDLE ({IDLE_STACK} w): {total} words = {total * 4 / 1024:.1f} KB "
          f"of configTOTAL_HEAP_SIZE = 64 KB.")
    return 0 if all_ok else 1


if __name__ == "__main__":
    sys.exit(main())
