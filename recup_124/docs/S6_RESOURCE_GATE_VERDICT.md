# S6 — Resource Gate Verdict

**Project:** recup_124  
**Sprint:** S6 (Runtime Scheduler / Delay Removal)  
**Verifier:** embedded-resource-monitor  
**Date:** 2026-03-22  

---

## 1. Verdict

| Result | Status |
|--------|--------|
| **Pass/Fail** | ❌ **FAIL** |
| **Blocking findings** | **3** |
| **Resource Gate** | **NO-GO** |

---

## 2. Executive Summary

Sprint 6 introduces RuntimeScheduler and removes runtime `delay()` in EEV init and Geo shutdown. However, the migration is **incomplete** and the project **does not compile**. Three blocking findings prevent acceptance.

---

## 3. Blocking Findings

### 🚫 B1: Compile Failure

**Severity:** BLOCKING  

**Evidence:** Build fails with multiple errors in `src/runtime_scheduler.cpp`:

```
error: 'wifi' was not declared in this scope (taskWiFiInit, taskServerComm)
error: invalid use of member 'RuntimeScheduler::eev_init_state_' in static member function
error: invalid use of member 'RuntimeScheduler::shutdown_state_' in static member function
... (same for shutdown_start_time_, shutdown_type_hp_)
```

**Root cause:**
- `wifi` not declared as `extern` in runtime_scheduler.cpp
- Static callbacks `taskEEVInit`, `taskShutdownSequence` access instance members; they must use `g_runtime_scheduler.` or be refactored

**Impact:** RAM/flash cannot be measured. Firmware cannot be deployed.

---

### 🚫 B2: Loop Timing Budget Violation

**Severity:** BLOCKING  

**Rule:** Выход за тайминговый бюджет loop → блокирующее замечание.

**Evidence:** Per `S6_LEGACY_CLEANUP_LIST.md` and `S6_CORE_ARCHITECTURE_MAP.md`, logic was to move from loop() to RuntimeScheduler tasks. In reality:

- **taskSafetyCheck:** Calls only `handleUart2()`; safety logic (flagZashita1/2/3, STOP_OnFault, etc.) remains in loop() and runs **every iteration**.
- **taskDefrostFSM:** Empty (condition check only). Full Defrost FSM (DEFROST_UPDATE, DEFROST_START, EEV, sR4/sR5/sR6) in loop() runs **every iteration**.
- **taskMainAlgorithm:** Empty. Start/Stop logic (Permit_toStart, startHP, shutdown) in loop() runs **every iteration**.
- **taskTENControl:** Partial logic; TEN block in loop() (lines 631–648) also runs **every iteration**.

Timing guards `previousMillis1`, `previousMillis2`, `previousMillis7`, `previousMillis8`, `previousMillis9` were removed. Logic now executes at loop rate (~200–1000 Hz) instead of 100 ms / 1000 ms / 5000 ms.

**Impact:**
- Behavioral change: Defrost, mode reversal, TEN run ~100×–1000× faster than designed.
- WCET: Every iteration runs ~400+ lines of safety/defrost/TEN/start-stop; risk of exceeding 166 ms budget.
- Potential watchdog starvation under load.

---

### 🚫 B3: Incomplete Migration / Logic Duplication

**Severity:** BLOCKING  

**Evidence:** S6 docs state "loop reduced from 800 to 100 lines". Actual loop(): **~746 lines** (356–1102). Scheduler tasks are stubs; loop still contains all original logic without rate limiting.

**Impact:** Architecture mismatch. Behavioral equivalence to pre-S6 cannot be guaranteed.

---

## 4. Non-Blocking Observations

| Item | Status |
|------|--------|
| delay() removal (EEV init, Geo shutdown) | ✅ State machines implemented correctly in design |
| delay(1000) in setup (SD retry) | ✅ Retained per S6_DELAY_REMOVAL_LIST (acceptable) |
| UART / Serial2 | ✅ No changes; no packet loss risk |
| Estimated RAM drift | +256 B (within <500 B budget) |
| TaskScheduler design | ✅ 16 slots, correct periods in init |

---

## 5. Artifacts Delivered

| Artifact | Path | Status |
|----------|------|--------|
| Resource Baseline & Drift | docs/S6_RESOURCE_BASELINE_DRIFT.md | Partial (build failed) |
| UART Throughput & Loss | docs/S6_UART_LOOP_LATENCY_REPORT.md | PASS |
| Loop Latency / Watchdog | docs/S6_UART_LOOP_LATENCY_REPORT.md | FAIL |
| Resource Gate Verdict | docs/S6_RESOURCE_GATE_VERDICT.md | This document |

---

## 6. Recommendations for Remediation

1. **Fix compile errors:**
   - Add `extern bool wifi;` to runtime_scheduler.cpp
   - Refactor taskEEVInit/taskShutdownSequence to use `g_runtime_scheduler.` for instance state, or make them non-static and pass `this`

2. **Complete migration or restore timing guards:**
   - **Option A:** Move full logic into scheduler tasks (taskSafetyCheck, taskDefrostFSM, taskMainAlgorithm) and remove from loop()
   - **Option B:** Restore previousMillis1,2,7,8,9 guards around blocks in loop() until migration is complete

3. **Verify WCET:** After build succeeds, instrument loop iteration time and confirm <166 ms worst-case.

---

## 7. Final Verdict

**Resource Gate: NO-GO**

- **Pass/Fail:** ❌ **FAIL**
- **Blocking findings:** **3** (compile failure, loop timing budget violation, incomplete migration)
- **Recommendation:** Do not accept S6 until B1, B2, B3 are addressed. Re-verify RAM/flash after successful build.

---

*Prepared by: embedded-resource-monitor*  
*Date: 2026-03-22*
