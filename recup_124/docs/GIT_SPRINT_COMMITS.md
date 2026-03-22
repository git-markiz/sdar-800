# Git: коммиты по завершении спринта

Дубликат политики для **отслеживаемого git** (папка `.cursor/` в `recup_124` в `.gitignore`).

## Политика

- После **Gate Decision: GO** по спринту (и прохождения `compile.ps1`) — **один осмысленный коммит** в ветку рефакторинга.
- Сообщение в стиле Conventional Commits + тег спринта:

```text
feat(sprint4): defrost shim + domain facades (FF off by default)

chore(sprint3): closeout GO, runtime evidence in tmp/startlogs.txt
```

## Что коммитить

- Код, `src/`, этот каталог `docs/`.
- Крупные логи с объекта — не коммитить (`tmp/` при необходимости в `.gitignore`).

## Кто делает коммит

- Локально вы или ассистент по явной просьбе. Пуш — только по запросу.

## Ссылки в IDE

- Runbook и статус: `.cursor/plans/` (не в git).
- Правила оркестрации: `.cursor/rules/refactoring-orchestration.mdc`
