# Поручение исполнителю: `middle-config-governance-engineer` (S5)

Скопируй в чат с агентом **middle-config-governance-engineer** (см. `.cursor/agents/MODEL_GUIDE.md` в IDE).

---

## Контекст

- Правила: `refactoring-orchestration` в `.cursor/rules/` (Lead выдал задачу).
- S4 **закрыт** (Gate Decision GO). Service contracts заморожены.
- **Runbook §5 S5:** Executor = middle-config-governance-engineer; Verifiers = verifier-behavioral-regression, embedded-resource-monitor.

## Зависимости S5

- S5 не стартует до заморозки service contracts из S4 — **выполнено**.
- Доступны: `src/domain/`, domain contracts, feature flags.

## Цель S5

- Ввести **ConfigStore** и унифицировать источники/валидацию параметров.
- Схема: `defaults < SD < runtime command`.
- Перенести чувствительные параметры из кодовых дефолтов в runtime-конфиг.
- Нормализовать формат хранения/валидации для уставок и коэффициентов.
- Добавить versioning конфигурации (версия схемы и миграция по умолчанию).

## Критерии приёмки (runbook + plan)

- Перезапуск сохраняет и корректно применяет конфиг.
- Не требуется редактирование исходников для смены окружения.
- Gate D (contracts) обязателен для S5.
- Без изменения поведения — behavioral equivalence.

## Запреты

- Изменение доменной логики вне scope конфигурации.
- Нарушение service contracts из S4.
- Снятие feature flags без регрессии.

## Артефакты на выход

1. ConfigStore schema
2. Precedence policy (defaults < SD < runtime)
3. Persistence/validation report
4. Migration Diff (если требуется)
