# Sprint 6: Golden Logs / Behavioral Checklist

**Purpose**: Explicit checklist for behavioral verification when golden baseline logs are unavailable (B4 remediation).

---

## EEV Init Sequence

| Step | Expected Serial Message | Timing | Source |
|------|-------------------------|--------|--------|
| 1 | `Отработка ЭРВ` | At sequence start | runtime_scheduler::runTaskEEVInit CLOSING |
| 2 | `SendERV` | On sendERV(-250) | var.ino sendERV() |
| 3 | `-250:0` (or `step:currentERV`) | Immediately after | Serial.println(erv_s) |
| 4 | `SendERV` | ~10s later | sendERV(200) |
| 5 | `200:200` | Immediately after | Serial.println(erv_s) |

**Timing**: 10s between close and open, 5s before completion. No "Запуск последовательности инициализации ЭРВ", no "Отработка ЭРВ - закрытие", no "[RuntimeScheduler]..." debug.

---

## Shutdown Sequence (Geo TypeHP=0)

| Step | Expected Message | Timing |
|------|------------------|--------|
| 1 | `Выключение насоса входящего` | After 15s delay |
| 2 | `Выключение насоса исходящего` | After next 15s |
| 3 | (silent) | IDLE reset |

---

## Startup Messages

| Message | When |
|---------|------|
| `Starting Sundue rEcup_124.x(ai)` | setup() |
| `Открытие жалюзи` | First Permit_toStart |
| `Старт` | After startHP() |
| `Рекуператор` / `Включение Вентиляторов` | From startHP() |

---

## Defrost FSM

| Message | When |
|---------|------|
| `Запрос оттайки по разнице температур (FSM)` | T3-T2 <= T3_T2_min |
| `Запрос оттайки по суммарному обмерзанию (FSM)` | checkDefrostNeeded |
| `Defrost FSM: HEATING -> ...` | State transition |
| `ВЫКлючаем ТЭН поддона (FSM)` | 3 min after defrost end |

---

## Verification Procedure

1. Run system through EEV init (SET_ON with comp1).
2. Capture Serial output; compare to above tables.
3. Confirm no extra/debug messages in EEV path.
4. For full baseline: run 30 min, capture all state transitions.

---

**Created**: 2026-03-22 (S6 remediation B4)  
**Status**: Explicit checklist — golden logs to be generated from pre-S6 branch when possible.
