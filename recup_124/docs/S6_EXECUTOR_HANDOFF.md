# Поручение исполнителю: `senior-core-runtime-refactorer` (S6)

Скопируй в чат с агентом **senior-core-runtime-refactorer** (см. `.cursor/agents/MODEL_GUIDE.md` в IDE).

---

## Контекст

- Правила: `refactoring-orchestration` в `.cursor/rules/`
- S5 **закрыт** (Gate Decision GO). ConfigStore schema, precedence policy зафиксированы в docs.
- **Runbook §5 S6:** Executor = senior-core-runtime-refactorer; Verifiers = verifier-timing-jitter-watchdog, embedded-resource-monitor, verifier-behavioral-regression, verifier-fsm-defrost-eev-sync, verifier-safety-sync.

## Зависимости S6

- S1–S5 закрыты. Core skeleton, adapters, safety, domain services, config docs — доступны.
- Доступны: `src/`, domain contracts, ConfigStore schema (docs).

## Цель S6

- Убрать **блокирующие runtime `delay()`** в runtime-путях (кроме допустимых setup).
- Свести `previousMillis*` к scheduler-слою с документированными периодами.
- Удалить неиспользуемые глобалы/функции/дублирующие пути.
- Подготовить итоговый архитектурный DoD: loop — тонкий orchestration, минимальный legacy.

## Критерии приёмки (runbook + plan)

- `loop()` — тонкий orchestration слой.
- Нет `delay()` в runtime path (кроме setup, где допустимо).
- Все периоды документированы и воспроизводимы.
- Объём глобального mutable state существенно сокращён.
- Gate C (timing) **обязателен** для S6.
- A, B — behavioral equivalence и safety/sync сохранены.

## Verifiers (после выполнения)

| Verifier | Scope |
|----------|-------|
| verifier-timing-jitter-watchdog | WCET, jitter, delay removal |
| embedded-resource-monitor | RAM/flash/loop latency |
| verifier-behavioral-regression | Golden logs, checklist |
| verifier-fsm-defrost-eev-sync | Defrost/EEV/Compressor sync |
| verifier-safety-sync | Safety consistency |

## Запреты

- Изменение доменной логики вне scope delay removal и legacy cleanup.
- Нарушение service contracts (S4).
- Любой drift таймингов, safety или Defrost/EEV/Compressor sync = критический риск.

## Артефакты на выход

1. **Delay Removal List** — что заменено и чем
2. **Legacy Cleanup List** — что удалено безопасно
3. **Scheduler Period Table** — task, period, jitter tolerance
4. **Core Architecture Map** (до/после вызовов из loop)
5. **Migration Diff** — изменённые файлы и обоснование

---

**Handoff issued:** lead-embedded-strangler-orchestrator  
**Timestamp:** 2026-03-22
