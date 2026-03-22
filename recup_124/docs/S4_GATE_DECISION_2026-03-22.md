# S4 Gate Decision — Formal Re-Verification (2026-03-22)

**Lead:** lead-embedded-strangler-orchestrator  
**Sprint:** 4 (Domain migration: Defrost, EEV, Compressor, Airflow, Humidity)  
**Trigger:** Post-remediation formal re-verification per runbook §7.1

---

## 1. Re-Verification Summary

**Compile-sanity:** PASS (`compile.ps1` OK)

**Verifiers invoked (runbook §5):**

| Verifier | Gate | Verdict | Blocking Findings |
|----------|------|---------|-------------------|
| verifier-fsm-defrost-eev-sync | B | FAIL | 1 (см. §2) |
| verifier-safety-sync | B | PASS | 0 |
| verifier-behavioral-regression | A | FAIL | 1 (см. §2) |
| verifier-timing-jitter-watchdog | C | PASS | 0 |
| embedded-resource-monitor | C | PASS | 0 |

---

## 2. Blocking Findings (Lead Analysis)

### Finding 1: FSM — «EEV never updated» — **OVERRULED by Lead**

**Verifier claim:** EEVController::update() never called in main loop.  
**Lead analysis:** FALSE POSITIVE. EEV update вызывается через `workERV()` (var.ino:364), которая вызывается из recup_124.ino:555. В workERV() — `eev_controller.update(sensors, eev_control)` в var.ino:391, 594. Вердикт верификатора FSM по этому пункту переопределён.

### Finding 2: Behavioral — Guards in EEVController — **UPHELD**

**Verifier claim:** S4 guards в eev_controller.cpp (строки 123–129, 968–974) меняют поведение при FF_S4_*=0.

**Код:**
- **123–129:** Блокировка перехода в DEFROST из SAFETY_HOLD. В baseline такого guard не было.
- **968–974:** Блокировка `forceState()` при выходе из DEFROST. Раньше forceState мог принудительно выйти из DEFROST.

**Impact:** При FF=0 поведение отличается от baseline — нарушение инварианта «без изменения поведения».

**Требуемое исправление:** Окружить оба guard условной компиляцией `#if FF_S4_EEV_SERVICE` (или `FF_S4_DOMAIN_LAYER`) и при FF=0 восстанавливать legacy-поведение.

---

## 3. Gates Summary

| Gate | Required | Result | Notes |
|------|----------|--------|-------|
| A (behavioral) | Yes | **FAIL** | Guards меняют поведение при FF=0 |
| B (safety/sync) | Yes | PASS | Safety ownership, transport isolation OK |
| C (timing/resource) | Yes (S4) | PASS | Loop 166ms, RAM/Flash OK |
| D (contracts) | Yes (S4) | PASS | Domain contracts, shims OK |

**Runbook §4:** Переход требует A + B. Gate A не пройден → **merge запрещён**.

---

## 4. Gate Decision: **NO-GO**

**Причина:** Behavioral equivalence (Gate A) нарушена — новые guards в EEVController без feature-flag.

**Blocking finding (единственный):**
- Feature-flag guards в `eev_controller.cpp`:
  1. DEFROST/SAFETY_HOLD block (строки 123–129) — при FF_S4_EEV_SERVICE=0 не блокировать переход
  2. forceState DEFROST block (строки 968–974) — при FF_S4_EEV_SERVICE=0 разрешать принудительный выход

---

## 5. Next Action

1. **Передать в `sprint-remediation-proxy`:**
   - Findings: один blocking — feature-flag guards в EEVController
   - Scope: только минимальные правки для behavioural equivalence при FF=0

2. **После remediation:** повторный запуск формальной верификации (verifiers).

3. **До GO:** не переходить к S5, не закрывать S4.

---

## 6. Risk Register (принято)

- FSM verifier не проследил вызов workERV() → var.ino; Lead вручную подтвердил наличие EEV update.
- При включении FF_S4_EEV_SERVICE потребуется отдельная замена `eev_controller.update/getState` на shim-макросы в var.ino и ha_integration.ino (см. Next Action в status).
