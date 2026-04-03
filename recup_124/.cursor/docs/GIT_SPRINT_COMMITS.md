# Git: коммиты по завершении спринта

## Политика

- После **Gate Decision: GO** по спринту (и прохождения `compile.ps1`) — **один осмысленный коммит** в ветку рефакторинга.
- Сообщение в стиле Conventional Commits + тег спринта:

```text
feat(sprint4): defrost shim + domain facades (FF off by default)

chore(sprint3): closeout GO, runtime evidence in tmp/startlogs.txt
```

- Опционально: лёгкий **git tag** `sprint/N-vYYYY-MM-DD` (не обязателен).

## Что коммитить

- Изменения кода и `src/`, `.cursor/plans/agent_orchestration_status.md`, brief’ы спринтов.
- **Не** коммитить секреты, личные `tmp/*.txt` с полными логами с объекта — при необходимости только обезличенные выдержки в `.cursor/reports/`.

## Кто делает коммит

- Разработчик локально, или ассистент **по явной просьбе** (`git add` / `git commit` с согласованным сообщением).
- Ассистент **не** пушит в remote без запроса.

## Ссылки

- Runbook: `agent_orchestration_runbook.md`
- Оркестрация: `.cursor/rules/refactoring-orchestration.mdc`
