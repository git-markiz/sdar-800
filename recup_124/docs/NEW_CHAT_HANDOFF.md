# Handoff для нового чата (recup_124 / S4)

## Текущий цикл

- **Ветка:** `ai_refactoring` (репозиторий `sdar-800`).
- **Спринт:** **S4** — миграция доменной логики (Defrost / EEV / Compressor / Airflow / Humidity).
- **Сборка:** `recup_124/compile.ps1` (FQBN с `PartitionScheme=huge_app`).

## Уже сделано (код на диске)

- `src/domain/` — фасады, `domain_feature_flags.h` (все `FF_S4_*` по умолчанию **0**).
- **`defrost_legacy_shim.h`** — макросы `DEFROST_*`; подключено в `recup_124.ino`, `var.ino`, `ha_integration.ino`. При `FF_S4_DEFROST_SERVICE=0` поведение как раньше.
- Правила оркестрации: в IDE `.cursor/rules/refactoring-orchestration.mdc` (ассистент = **Lead**, не подменяет исполнителя без согласия).

## Как работать дальше (обязательно)

1. **Роль ассистента в чате:** только **`lead-embedded-strangler-orchestrator`** — короткие поручения, без длинной реализации в одном окне.
2. **Исполнитель кода по S4:** **`senior-domain-control-migrator`** — отдельная сессия/чат или явное поручение.
3. **После изменений:** `.\compile.ps1` → верификаторы из runbook **§5 Sprint 4** → Gate Decision в `agent_orchestration_status.md` (файл в `.cursor/plans/`, в git дублируй смысл в `docs/` при необходимости).
4. **Коммиты:** см. `docs/GIT_SPRINT_COMMITS.md`; `recup_124/.cursor/` в `.gitignore` — важные копии лежат в **`docs/`**.

## Следующий шаг (содержание)

- Продолжить S4 по **`docs/S4_EXECUTOR_HANDOFF.md`** и **`docs/SPRINT_4_BRIEF.md`**: EEV/компрессор под узкими флагами, migration diff, затем верификаторы.

## Что прикрепить в новом чате (@)

Минимум:

- `recup_124/docs/NEW_CHAT_HANDOFF.md` (этот файл)
- `recup_124/docs/S4_EXECUTOR_HANDOFF.md`
- `.cursor/rules/refactoring-orchestration.mdc` (если чат видит `.cursor`)

Первое сообщение пользователя можно формулировать так:

> Продолжаем S4. Роль Lead только. Прочитай `docs/NEW_CHAT_HANDOFF.md` и `docs/S4_EXECUTOR_HANDOFF.md`. Дай одно поручение `senior-domain-control-migrator` и список верификаторов после — без правки кода в этом чате.

## Инвариант

Поведение при всех `FF_S4_* = 0` не должно меняться относительно baseline без отдельного gate и тестов на железе.
