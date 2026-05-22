# Code Review — Sprint Cool + Cust Persist

## Meta

- Date: 2026-05-20
- Reviewer: Lead (implementation pass)
- Tracks: B (MQTT → SD), A (table EEV cool)
- compile.ps1: **PASS** (esp32:esp32:esp32:PartitionScheme=huge_app)

## Verdict

**PASS** — можно выкатывать на стенд; полевая матрица INT обязательна.

## Changes

| File | Change |
|------|--------|
| `communication.ino` | `persistCustToSD()`, `ParseSet` reads `rekupMode` field 4 |
| `ha_integration.ino` | persist after power/mode/temp; PID Direction on mode |
| `ha_config.h` | prototype `persistCustToSD()` |
| `local_config.ino` | `rekupMode = 1` default |
| `var.ino` | `workERV_tableCool()`, branch in `workERV()` |

## Findings

| ID | Sev | Issue | Action |
|----|-----|-------|--------|
| CR-001 | MINOR | `modeHP_ONstart` не обновляется при MQTT mode — возможен restart по блоку 937–946 | Принять: restart при Hz&lt;3 — безопасный путь |
| CR-002 | MINOR | `STOP_OnFault` не сбрасывает sR4 в cool | Out of scope; в COOLING_MODE_ANALYSIS P0 |
| CR-003 | INFO | Таблица cool только при `ERV_mode==1` (SD eng_soft) | Документировано |

## Checklists signed

- [x] General L2 (no delay in new paths, snprintf buffer, compare-before-write SD)
- [x] Track B B.3
- [x] Track A A.3

## Field test required (INT)

См. `docs/COOLING_MODE_ANALYSIS.md` — секция INT-1..7.
