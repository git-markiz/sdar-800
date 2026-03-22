# S6 — UART Throughput & Loop Latency Report

**Project:** recup_124  
**Sprint:** S6  
**Verifier:** embedded-resource-monitor  
**Date:** 2026-03-22  

---

## 1. UART Throughput & Loss

### 1.1 Scope

Per S6 migration, no UART/Serial2 protocol code was modified. Task scheduler does not alter communication paths.

| Channel | Protocol | S6 Change | Status |
|---------|----------|-----------|--------|
| Serial (USB) | 115200 | None | ✅ Unchanged |
| Serial2 (MEGA) | 9600, pins 16/17 | None | ✅ Unchanged |
| inputUART2.reserve(400) | Buffer | None | ✅ Unchanged |

### 1.2 Remaining delay() in Communication

| Location | Code | Context | Risk |
|----------|------|---------|------|
| recup_124.ino:357 | delay(1000) | setup() SD retry | LOW (setup only) |
| communication.ino:607 | delay(1) | OTA HTTP download loop | LOW (conditional) |

**Finding:** No new UART-related blocking. `delay(1)` in OTA path is conditional (firmware update only), not in main runtime loop.

### 1.3 Verdict: UART Throughput & Loss

**PASS** — No packet loss risk introduced. No UART code touched in S6.

---

## 2. Loop Latency & Watchdog Compatibility

### 2.1 Intended Architecture (per S6 docs)

- Main loop: thin orchestration only
- g_app.tick() + g_runtime_scheduler.tick()
- Critical 166 ms path for main regulator

### 2.2 Actual Loop Structure (recup_124.ino:356–1102)

| Block | Lines | Timing Guard | Execution Rate |
|-------|-------|--------------|----------------|
| g_app.tick() | 362 | None | Every iteration |
| g_runtime_scheduler.tick() | 366 | None | Every iteration |
| Main regulator (co==5) | 370–439 | `now_ms - previousMillis >= 166` | Every 166 ms ✅ |
| Safety checks | 441–624 | **None** | **Every iteration** ⚠️ |
| TEN control | 631–648 | **None** | **Every iteration** ⚠️ |
| Defrost FSM | 653–725 | **None** | **Every iteration** ⚠️ |
| Start/Stop algorithm | 731–819 | **None** | **Every iteration** ⚠️ |
| MQTT/HA | 422–444 | Static timers | 5–10 s |

### 2.3 Timing Violation (Blocking)

**S6 docs claim:** Safety (1000 ms), TEN (5000 ms), Defrost (1000 ms), Main algo (100 ms) moved to RuntimeScheduler.

**Reality:** 
- Scheduler tasks are **stubs** (taskSafetyCheck → handleUart2 only; taskDefrostFSM/taskMainAlgorithm → empty).
- Original timing guards (previousMillis1,2,7,8,9) were **removed**.
- Logic remains in loop() and runs **every iteration** (~1–5 ms).

**Impact:**
1. **Behavioral change:** Defrost FSM, mode reversal, TEN logic now tick at ~200–1000 Hz instead of 0.2–10 Hz.
2. **WCET risk:** Every loop runs ~400+ lines of safety/defrost/TEN/algo. Worst-case latency may exceed 166 ms budget.
3. **Watchdog:** 5 s timeout; if WCET > 166 ms sustained, risk of timeout. Needs measurement (blocked by compile).

### 2.4 Budget Check

| Metric | S5 Baseline | S6 | Status |
|--------|------------|-----|--------|
| Main loop period | 166 ms | 166 ms | ✅ |
| WCET (estimated) | ~60 ms | **Unknown (higher)** | ⚠️ |
| Watchdog timeout | 5 s | 5 s | ✅ |
| Feed interval | 166 ms | 166 ms | ✅ |

### 2.5 Verdict: Loop Latency / Watchdog

**FAIL** — Logic that should run at 100/1000/5000 ms now runs every iteration. Timing budget violated; behavioral equivalence broken. WCET cannot be measured (no build).

---

## 3. Summary

| Report | Verdict |
|--------|---------|
| UART Throughput & Loss | ✅ PASS |
| Loop Latency / Watchdog | ❌ FAIL (timing violation) |
