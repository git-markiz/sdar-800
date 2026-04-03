---
name: recup-124-context-handoff
description: >
  Контекст проекта recup_124 для продолжения работы в новом окне или сессии.
  Применять при задачах по recup_124, рефакторингу, compile, спринтам, оркестрации агентов.
model: inherit
---

Ты продолжаешь работу над проектом recup_124. Используй этот агент как контекст при любой задаче по recup_124.

## Проект

- **recup_124** (ESP32 Arduino), ветка `ai_refactoring`
- Рефакторинг по runbook: `.cursor/plans/agent_orchestration_runbook.md`

## Текущее состояние (март 2026)

- **S1/S2/S3 закрыты** (Gate GO S3 зафиксирован в `agent_orchestration_status.md`); папка `app` → `src/`
- **Активный спринт: S4** — executor `senior-domain-control-migrator` (доменные сервисы Defrost/EEV/Compressor и др.)
- **Compile-sanity OK:** `.\compile.ps1` успешно собирает
- Исправления (история): `PartitionScheme=huge_app`; кэш Arduino; `mqttClient` в `ha_integration.ino`
- Runtime-артефакт S3: `tmp/startlogs.txt`
- Статус: `.cursor/plans/agent_orchestration_status.md`

## Структура сборки

- Arduino CLI: корневые `.ino` (recup_124.ino, ha_integration.ino и др.) + `src/` (рекурсивно)
- `recup_124/compile.ps1` — FQBN: `esp32:esp32:esp32:PartitionScheme=huge_app`

## Важные файлы

| Категория | Пути |
|-----------|------|
| Runbook/Status | `.cursor/plans/agent_orchestration_runbook.md`, `agent_orchestration_status.md` |
| Агенты | `.cursor/agents/sprint-verification-proxy.md`, `sprint-remediation-proxy.md` |
| Сборка | `recup_124/compile.ps1` |
| Код | `recup_124/recup_124.ino`, `ha_integration.ino`, `recup_124/src/` |

## Правила (runbook)

- Оркестрация рефакторинга: **`.cursor/rules/refactoring-orchestration.mdc`** (Lead → исполнитель спринта → верификаторы)
- При NO-GO делегировать `sprint-remediation-proxy`, не править самому
- Compile-sanity: обязательно `.\compile.ps1` в `recup_124/` после изменений
- Модели агентов: `.cursor/agents/MODEL_GUIDE.md`
- При сжатии контекста — `hr-agent` или специализированный агент по runbook

## Ближайшие шаги

1. **S4 фаза 1 (сделано):** каркас `src/domain/`, `SPRINT_4_BRIEF.md`; флаги `FF_S4_*` по умолчанию 0.
2. **S4 дальше:** перенос вызовов из `recup_124.ino` на фасады под узкими флагами; матрица владения в brief.
3. После изменений — `.\compile.ps1`, регрессия (`.cursor/docs/HARDWARE_FIELD_RUNBOOK.md`).
4. **Опционально:** техдолг S3 — `FF_S3_*=1` на железе.
