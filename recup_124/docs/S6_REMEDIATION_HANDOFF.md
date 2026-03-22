# Handoff: sprint-remediation-proxy (S6 NO-GO)

**Скопируй в чат с агентом `sprint-remediation-proxy`.**

---

## Контекст

- **Sprint:** S6
- **Gate Decision:** NO-GO (runbook §7.1)
- **Правило:** только минимальные blocking-фиксы, без рефакторингов вне findings.

---

## Blocking Findings (из верификации S6)

### 1. embedded-resource-monitor — FAIL (compile + timing + migration)

| ID | Категория | Описание | Минимальный fix |
|----|-----------|----------|-----------------|
| **B1** | compile/link | Компиляция падает: `runtime_scheduler.cpp` — нет `extern bool wifi`; статические колбэки `taskEEVInit`, `taskShutdownSequence` обращаются к полям экземпляра | Добавить `extern bool wifi;` в `runtime_scheduler.cpp`; переписать `taskEEVInit`/`taskShutdownSequence` на доступ через `g_runtime_scheduler.` (или привести к non-static) |
| **B2** | timing/resource | Нарушение таймингового бюджета loop: safety/Defrost/TEN выполняются каждый проход вместо периодических | Перенести safety/Defrost/TEN в периодические задачи scheduler или обернуть в `shouldRunPeriodic()` — восстановить периодичность согласно S6_SCHEDULER_PERIOD_TABLE |
| **B3** | migration | Незавершённая миграция: loop ~746 строк вместо целевых ~100 | **ESCALATE при необходимости.** Минимальный fix — только если остаток — очевидные дубли или вызовы без логики; иначе вернуть ESCALATE |

### 2. verifier-behavioral-regression — FAIL

| ID | Категория | Описание | Минимальный fix |
|----|-----------|----------|-----------------|
| **B4** | behavioral | Нет golden logs | Зафиксировать baseline логов или чеклист сообщений; если golden создать нельзя — explicit checklist в docs |
| **B5** | behavioral | EEV sequence drift: сообщения изменены (см. S6_BEHAVIORAL_REGRESSION_REPORT) | Восстановить оригинальные Serial-сообщения EEV (например «Отработка ЭРВ - закрытие» и др.) — behavioral equivalence |

### 3. Остальные верификаторы (для справки)

| Verifier | Verdict | Действие remediation |
|----------|---------|----------------------|
| verifier-timing-jitter-watchdog | CONDITIONAL PASS | Мониторить после B2 |
| verifier-fsm-defrost-eev-sync | PASS | — |
| verifier-safety-sync | PASS | — |

---

## Scope ограничения

- **Только** blocking findings B1, B2, B4, B5.
- B3: если для исправления требуется полный рефакторинг loop — вернуть **ESCALATE** с кратким обоснованием.
- Запрещено: изменение доменной логики, service contracts, добавление фич.

---

## Изменённые файлы/модули (S6)

- `src/runtime_scheduler.cpp`, `src/runtime_scheduler.h`
- `recup_124.ino` (loop, orchestration)
- `var.ino`, `communication.ino`, `ha_integration.ino` (если затронуты вызовы)

---

## Алгоритм (sprint-remediation-proxy)

1. Исправить **B1** (compile) — без этого остальное бесполезно.
2. Исправить **B2** (timing budget).
3. Исправить **B4**, **B5** (behavioral).
4. Оценить **B3**: если минимальный fix невозможен — ESCALATE.
5. Выполнить `.\compile.ps1` из `recup_124/`.
6. Запустить **sprint-verification-proxy** на re-check S6.
7. Вернуть итог: Applied Fixes, Unresolved, Re-Verification Verdict.

---

## Reference

- Runbook: `.cursor/plans/agent_orchestration_runbook.md` §7.1
- Agent: `.cursor/agents/sprint-remediation-proxy.md`
- S6 reports: `docs/S6_*`, в т.ч. `S6_BEHAVIORAL_REGRESSION_REPORT.md`, `S6_RESOURCE_GATE_VERDICT.md`

---

**Handoff issued:** lead-embedded-strangler-orchestrator  
**Timestamp:** 2026-03-22
