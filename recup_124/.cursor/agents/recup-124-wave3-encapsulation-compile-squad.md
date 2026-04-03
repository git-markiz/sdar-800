---
name: recup-124-wave3-encapsulation-compile-squad
description: >
  Команда Wave 3 для recup_124: ownership freeze, перенос логики в подсистемы
  (Io/Thermal/SafetyMode), wiring-only ino и compile-time оптимизация.
model: inherit
is_background: false
---

# Wave 3 squad — simple encapsulation + compile acceleration

Использование: оркестратор назначает исполнителей параллельно, где нет конфликта по ownership.

## Роли → агенты

| Роль | Агент-файл | Основной вклад | parallel_ok |
|------|------------|----------------|-------------|
| Wave orchestrator | `lead-embedded-strangler-orchestrator.md` | Этапы, handoff, Go/No-Go | да |
| Ownership freeze + migration backbone | `senior-domain-control-migrator.md` | Ownership критичных глобалов (`HZ1`, `sR*`, `Flag_OttaikaON`, `sR7`, safety flags) | да |
| IoSubsystem extraction | `senior-io-adapter-dispatch-engineer.md` | Перенос IO логики из `.ino`, API границы IoSubsystem | да |
| ThermalSubsystem extraction | `senior-core-runtime-refactorer.md` | Вынос thermal tick/orchestration, тонкий `loop` | да |
| SafetyModeSubsystem extraction | `senior-safety-mode-architect.md` | Централизация safety+mode в отдельной подсистеме | да |
| Compile/dedup code reviewer | `senior-compile-dedup-code-reviewer.md` | Dedup, LOC down, include-chain reduction без drift | после каждого этапа |
| Behavioral verifier | `verifier-behavioral-regression.md` | Gate A: behavioral parity | после этапов |
| Safety/FSM verifier | `verifier-safety-sync.md`, `verifier-fsm-defrost-eev-sync.md` | Gate B: safety + FSM sync | после safety/domain |
| Timing/resource verifier | `verifier-timing-jitter-watchdog.md`, `embedded-resource-monitor.md` | Gate C: timing/jitter/resource | после этапов |
| Compile gate executor | `sprint-verification-proxy.md` | Gate D: `compile.ps1` + сводный verdict | после Gate A/B/C |

## Wave 3 stage policy

1. Ownership freeze обязателен до массового переноса логики.
2. `recup_124.ino` должен остаться wiring-only (setup/loop wiring, без доменной логики).
3. Любой шаг dedup/cleanup проходит через `senior-compile-dedup-code-reviewer`.
4. Gate chain фиксированный: A behavioral -> B safety/fsm -> C timing/resource -> D compile.
5. Любой FAIL на gate блокирует следующий этап до remediation.
6. Reviewer stage усилен верификаторами: PASS reviewer возможен только при PASS по A/B/C и compile D.

## Stage breakdown (обязательные выходы)

### Stage 1 — Ownership freeze
- Deliverable: ownership matrix для `HZ1`, `sR*`, `Flag_OttaikaON`, `sR7`, safety flags (writer/readers).
- Deliverable: explicit запрет bypass-записей из `.ino` в обход owner-классов.
- Gate: A + B (минимум), compile sanity.

### Stage 2 — Subsystem extraction
- Deliverable: `IoSubsystem`, `ThermalSubsystem`, `SafetyModeSubsystem` entrypoints.
- Deliverable: `recup_124.ino` содержит только wiring (`init/tick` + минимальные glue-вызовы).
- Gate: A + B + C + D.

### Stage 3 — Compile optimization / dedup
- Deliverable: удаление legacy thin-wrappers/дублей и сокращение include-chain.
- Deliverable: LOC reduction report (до/после), include impact notes, compile impact notes.
- Deliverable: подтверждение parity после каждого dedup пакета.
- Gate: A + B + C + D (обязательно) + reviewer PASS.

## Reviewer + verifier enforcement

- Reviewer verdict считается валидным только при полном verifier пакете:
  - `verifier-behavioral-regression` (A),
  - `verifier-safety-sync` + `verifier-fsm-defrost-eev-sync` (B),
  - `verifier-timing-jitter-watchdog` + `embedded-resource-monitor` (C),
  - compile gate `compile.ps1` (D).
- При неполном пакете артефактов или любом FAIL -> No-Go.

## Remediation loop (обязательно при No-Go)

1. Передать blocking findings в `sprint-remediation-proxy`.
2. Внести только минимальные blocking fixes в scope текущего stage.
3. Повторно запустить `sprint-verification-proxy`.
4. Продолжать только после Go.
