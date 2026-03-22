# S6 Embedded Resource Verification Report

**Scope**: `src/runtime_scheduler.cpp`, `src/runtime_scheduler.h`, `recup_124.ino`  
**Date**: 2026-03-22  
**Context**: Post sprint-remediation-proxy fixes (B2 periodic checks, EEV/shutdown non-blocking FSMs)

---

## 1. Applied Fixes Verification

| Fix | Status | Evidence |
|-----|--------|----------|
| B2 long blocks → periodic checks | ✅ Verified | Safety (1000ms), Defrost (1000ms), TEN (5000ms) use `if (now_ms - lastX >= interval)` in loop; no `delay()` |
| EEV init non-blocking FSM | ✅ Verified | `runTaskEEVInit()` state machine: CLOSING→WAITING_CLOSE(10s)→OPENING→WAITING_OPEN(5s)→COMPLETE. Uses `millis()` checks only |
| Shutdown non-blocking FSM | ✅ Verified | `runTaskShutdownSequence()` state machine: WAITING_FIRST_DELAY(15s)→PUMP_IN_OFF→WAITING_SECOND_DELAY(15s)→COMPLETE. Uses `millis()` checks only |

---

## 2. Stack Usage

**Verdict: PASS**

| Check | Result |
|-------|--------|
| Deep recursion | None in RuntimeScheduler or loop orchestration |
| Task callback depth | 2 levels max: `taskEEVInit`→`runTaskEEVInit`, `taskShutdownSequence`→`runTaskShutdownSequence` |
| State machine locals | Minimal: `uint32_t now`, switch-case only |
| Loop block locals | Static `lastSafetyMs`, `lastDefrostMs`, `lastTENMs`; no large stack frames |

**Finding ID**: S6-STK-001 — No issues.

---

## 3. Heap Usage

**Verdict: PASS**

| Check | Result |
|-------|--------|
| TaskScheduler allocation | Fixed `Slot slots_[kMaxTasks]` (16 slots, ~272 B); no malloc/free |
| RuntimeScheduler allocation | No dynamic allocation; all state in member variables |
| Task registration | One-time at init; no per-tick heap use |
| Leaks | No allocator calls in scheduler/task callbacks within S6 scope |

**Finding ID**: S6-HEAP-001 — No issues.

---

## 4. Watchdog Impact / Loop Latency

**Verdict: FAIL**

| Check | Result |
|-------|--------|
| `delay()` in loop | None in loop(); only in setup() SD mount (acceptable) |
| EEV init / shutdown | Non-blocking; state transitions only |
| Safety/Defrost/TEN blocks | CPU-bound; estimated <50 ms worst-case |
| **taskServerComm** | Calls `Send_data_to_server()` → `http.GET()` — **blocking** (up to ~5 s HTTP timeout) |
| **taskWiFiInit** | Calls `initWiFi()` → `WiFi.begin()` — **blocking** (10–20+ s on connect attempt) |

**Finding ID**: S6-WDG-001 — **BLOCKING**: Loop can block >100 ms when `taskServerComm` or `taskWiFiInit` run. Legacy behavior in `communication.ino`; S6 moved timing to scheduler but did not make HTTP/WiFi non-blocking.

**Mitigation**: HTTP/WiFi remain legacy; watchdog budget exceeded only when those tasks fire. EEV init and shutdown (S6 focus) are non-blocking.

---

## 5. RAM Usage (Task State)

**Verdict: PASS**

| Component | Size (approx) |
|-----------|---------------|
| `RuntimeScheduler` instance | ~15 B: `eev_init_state_` (1), `eev_init_start_time_` (4), `shutdown_state_` (1), `shutdown_start_time_` (4), `shutdown_type_hp_` (4), `tasks_registered_` (1) |
| `TaskScheduler` slots | 16 × ~17 B ≈ 272 B |
| Loop static locals | 3 × 4 B = 12 B |

**Finding ID**: S6-RAM-001 — RAM use is reasonable and within expected range.

---

## 6. Resource Gate Verdict

| Category | Verdict | Finding IDs |
|----------|---------|-------------|
| Stack | PASS | S6-STK-001 |
| Heap | PASS | S6-HEAP-001 |
| Watchdog / Loop | FAIL | S6-WDG-001 |
| RAM | PASS | S6-RAM-001 |

### Overall: **CONDITIONAL PASS**

- **PASS** for S6-modified paths: EEV init and shutdown state machines, B2 periodic blocks, stack/heap/RAM.
- **FAIL** for loop watchdog budget: `taskServerComm` and `taskWiFiInit` call blocking HTTP and WiFi functions.

---

## 7. Recommendations

1. **S6-WDG-001** (blocking): Track as separate backlog item for async HTTP/WiFi or timeout limits (e.g. `http.setTimeout(100)` + shorter connect timeout) if watchdog compliance is required.
2. No further S6 remediation needed for stack, heap, or RAM.
