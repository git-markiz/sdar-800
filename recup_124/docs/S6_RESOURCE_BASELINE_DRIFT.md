# S6 — Resource Baseline & Drift Report

**Project:** recup_124  
**Sprint:** S6 (Runtime Scheduler / Delay Removal)  
**Verifier:** embedded-resource-monitor  
**Date:** 2026-03-22  

---

## 1. Executive Summary

| Criterion | S4/S5 Baseline | S6 Status | Drift |
|-----------|---------------|----------|-------|
| Compile | ✅ Success | ❌ **FAIL** | N/A |
| RAM/Heap | 69,320 B | **N/A (no build)** | — |
| Flash | 1,876,079 B | **N/A (no build)** | — |
| Memory layout (estimated) | — | +288 B scheduler | +256 B |

**Critical:** Build fails. RAM/flash cannot be measured until compile succeeds.

---

## 2. Baseline Reference (S4 Post-Remediation)

Per `docs/S4_VERIFICATION_ARTIFACTS.md`:
- **Flash:** 1,876,079 B
- **RAM:** 69,320 B
- **Loop period:** 166 ms (main regulator)

---

## 3. S6 Memory Layout Analysis (Static)

### 3.1 Added Structures

| Component | Size (bytes) | Location |
|-----------|-------------|----------|
| TaskScheduler slots (16 × 16) | 256 | task_scheduler.cpp |
| RuntimeScheduler EEV state | ~12 | runtime_scheduler.h |
| RuntimeScheduler Shutdown state | ~16 | runtime_scheduler.h |
| tasks_registered_ | 4 | runtime_scheduler |
| **Total added** | **~288** | |

### 3.2 Removed Globals

| Variable | Size | Status |
|----------|------|--------|
| previousMillis1..9, _toServer, _initWifi | 8 × 4 = 32 | REMOVED |

### 3.3 Net Change (Estimated)

- Added: ~288 B  
- Removed: ~32 B  
- **Net RAM:** +256 B (within S6_EXECUTOR_SUMMARY "acceptable <500 B")

### 3.4 Flash Estimate

- New files: `task_scheduler.cpp/h`, `runtime_scheduler.cpp/h`  
- Estimated: +2–4 KB (not measurable without build)

---

## 4. Drift Assessment

| Metric | Baseline | S6 | Within Budget? |
|--------|----------|-----|----------------|
| RAM increase | — | +256 B (est.) | ✅ <500 B |
| Flash increase | — | +2–4 KB (est.) | ⚠️ Not measured |
| Unexplained memory growth | — | None | ✅ |
| Packet loss risk | — | None (no UART changes) | ✅ |

---

## 5. Blocking Issues (Prevent Measurement)

1. **Compile failure** — `runtime_scheduler.cpp` errors:
   - `wifi` not declared in taskWiFiInit/taskServerComm
   - Static callbacks (`taskEEVInit`, `taskShutdownSequence`) access instance members (`eev_init_state_`, `shutdown_state_`, etc.)

2. **Logic duplication** — Safety, Defrost, TEN, Main algorithm remain in loop() and run **every iteration**; scheduler tasks are stubs. Original timing guards (previousMillis1,2,7,8,9) removed. See S6_RESOURCE_GATE_VERDICT.md.

---

**Status:** Drift report incomplete until build succeeds. Estimated drift within documented limits, but verification blocked by compile errors.
