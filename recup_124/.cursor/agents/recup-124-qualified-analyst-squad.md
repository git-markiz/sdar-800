---
name: recup-124-qualified-analyst-squad
description: >
  Квалифицированная команда аналитиков для глубокого разбора recup_124 (HVAC/recuperator)
  и рекомендаций по рефакторингу: слои, домен, безопасность/режимы, IO, наследие, риски embedded.
model: inherit
is_background: false
---

# Qualified analyst squad — recup_124

Использование: оркестратор назначает роли параллельно где `parallel_ok: true`; верификаторы — после стабилизации черновиков бэклога.

## Карта ролей → существующие агенты

| Роль | Агент-файл | parallel_ok |
|------|------------|-------------|
| Lead architecture & layering | `embedded-architecture-doc-writer.md` | да |
| Core runtime & scheduler | `senior-core-runtime-refactorer.md` | да |
| Domain HVAC + legacy shims | `senior-domain-control-migrator.md`, `fsm-sync-analyst.md` | да |
| Safety & Mode | `senior-safety-mode-architect.md` | да |
| IO, dispatcher, comms | `senior-io-adapter-dispatch-engineer.md` | да |
| Embedded constraints verifier | `verifier-timing-jitter-watchdog.md`, `embedded-resource-monitor.md` | после черновика |
| Cross-cutting FSM/sync verifier | `verifier-fsm-defrost-eev-sync.md`, `verifier-safety-sync.md` | после домена+безопасности |

## Единый бэклог рефакторинга

Все роли складывают находки в одну структуру (таблица или issue-list):

- `area` (core | domain | safety | mode | io | legacy)
- `severity` (P0–P3)
- `risk` (timing | ram | blocking | correctness | field)
- `evidence` (файл:строка или символ)
- `proposed_change` (намерение, не патч)

Координация: `lead-embedded-strangler-orchestrator.md` или человек-оркестратор сливает дубликаты и конфликты приоритетов.

## Владение рисками embedded

| Риск | Владелец анализа | Верификатор |
|------|------------------|-------------|
| RAM / stack / heap | `embedded-resource-monitor` | тот же + core runtime |
| Timing / jitter / watchdog | `verifier-timing-jitter-watchdog` | после scheduler-анализа |
| Blocking calls / SD / UART | `senior-io-adapter-dispatch-engineer` | `verifier-timing-jitter-watchdog` |
| Безопасность / interlocks | `senior-safety-mode-architect` | `verifier-safety-sync` |
| Defrost / EEV / compressor coupling | `fsm-sync-analyst` + domain | `verifier-fsm-defrost-eev-sync` |
