# Wave 2 — полный состав: команда и верификаторы

**Где физически лежат агенты:** папка  
`recup_124/.cursor/agents/*.md`  
— это профили для Cursor (описание роли, не исполняемый код).

**Оркестрация:** `lead-embedded-strangler-orchestrator.md` назначает задачи по плану Wave 2 и карте HR:  
`recup_124/.cursor/agents/recup-124-qualified-analyst-squad.md`.

**Текущий статус фаз:** `recup_124/agent_orchestration_status.md`.

---

## Таблица: роль → файл агента

Все пути от корня папки проекта скетча `recup_124/`.

| Роль (RU) | Файл агента | Тип | Примечание |
|-----------|-------------|-----|------------|
| Ведущий оркестратор Strangler | `.cursor/agents/lead-embedded-strangler-orchestrator.md` | Lead | Фазы A–F, Go/No-Go, handoff |
| HR / подбор ролей | `.cursor/agents/hr-agent.md` | HR | Формирование squad |
| Карта аналитиков (squad) | `.cursor/agents/recup-124-qualified-analyst-squad.md` | HR | parallel_ok, риски embedded |
| Архитектура, ADR, границы слоёв | `.cursor/agents/embedded-architecture-doc-writer.md` | Исполнитель | C3, D/F поддержка |
| Runtime, планировщик | `.cursor/agents/senior-core-runtime-refactorer.md` | Исполнитель | Стык C с тиками; D3 |
| Домен HVAC, legacy | `.cursor/agents/senior-domain-control-migrator.md` | Исполнитель | Фаза D |
| IO, UART, dispatch | `.cursor/agents/senior-io-adapter-dispatch-engineer.md` | Исполнитель | **Фаза C (primary)**; E2 BLE |
| Safety / Mode | `.cursor/agents/senior-safety-mode-architect.md` | Исполнитель | Фаза E |
| Конфиг, bootstrap | `.cursor/agents/middle-config-governance-engineer.md` | Исполнитель | Фаза E1 |
| FSM sync (defrost/EEV) | `.cursor/agents/fsm-sync-analyst.md` | Исполнитель | Фаза D2 |
| Регрессия поведения | `.cursor/agents/verifier-behavioral-regression.md` | Верификатор | Ворота C, D, E |
| Тайминг / jitter / watchdog | `.cursor/agents/verifier-timing-jitter-watchdog.md` | Верификатор | Ворота C; критич. |
| Safety-синхронизация | `.cursor/agents/verifier-safety-sync.md` | Верификатор | Ворота D, E |
| Defrost / EEV / compressor | `.cursor/agents/verifier-fsm-defrost-eev-sync.md` | Верификатор | Ворота D |
| RAM / stack / heap | `.cursor/agents/embedded-resource-monitor.md` | Верификатор | Ворота C, F |
| Полевые прогоны | `.cursor/agents/hardware-field-test-runner.md` | Исполнитель | Фаза F, по необходимости |
| Remediation | `.cursor/agents/sprint-remediation-proxy.md` | Прокси | После No-Go |
| Сводная верификация | `.cursor/agents/sprint-verification-proxy.md` | Прокси | Сбор отчётов |
| FSM verification (углубл.) | `.cursor/agents/fsm-verification-engineer.md` | Опционально | Сложные FSM |
| Синхронизация подсистем | `.cursor/agents/embedded-sync-engineer.md` | Опционально | Гонки |
| Общий верификатор | `.cursor/agents/verifier.md` | Опционально | Универсальный чеклист |
| SD / диагностика | `.cursor/agents/embedded-sd-diag-logger.md` | Опционально | SD / trace |

---

## Фаза C (текущая): краткий Sprint Brief

**Primary:** `senior-io-adapter-dispatch-engineer`  
**Поддержка:** `embedded-architecture-doc-writer`, при стыке с тиками — `senior-core-runtime-refactorer`.

**Scope:** фасад Mega (`UartMegaAdapter` / MegaLink): `send*` + `handleUart2` из `var.ino`; wiring в `recup_124.ino` минимально; паритет протокола; без фаз D/E.

**Ворота C → D:** `verifier-timing-jitter-watchdog`, `embedded-resource-monitor`, `verifier-behavioral-regression`.

**Порядок задач после brief:**

1. Baseline timing/RAM на коммите после B1 — верификаторы timing + resource-monitor.  
2. **C1** — `send*` за фасад — IO engineer.  
3. **C2** — `handleUart2` в адаптер — IO engineer.  
4. **C3** — ADR / контракт Mega — architecture writer.  
5. Gate C — `sprint-verification-proxy` при необходимости.

---

## Связанные документы

| Документ | Назначение |
|----------|------------|
| `.cursor/plans/subsystem_class_refactor_wave2.plan.md` | План фаз A–F |
| `docs/WAVE2_INTERFACE_CONTRACT.md` | Контракт границ (G1–G5) |
| `docs/MODULE_MAP.md` | Карта модулей |
| `.cursor/plans/agent_orchestration_runbook.md` | Runbook агентов |
