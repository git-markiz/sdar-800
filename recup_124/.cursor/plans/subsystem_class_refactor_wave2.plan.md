---
name: Subsystem classes — Wave 2
overview: "Вторая волна после спринтов 1–6: вынести монолит recup_124.ino и var.ino в классы по подсистемам, сохранить Strangler и поведение. Команда и фазы сформированы через hr-agent."
todos:
  - id: wave2-phase-a
    content: "Фаза A: MODULE_MAP, WAVE2_INTERFACE_CONTRACT, ownership"
    status: completed
  - id: wave2-phase-b1
    content: "Фаза B1: единый 166ms — co==5 + BLE в taskMainSecondary"
    status: completed
  - id: wave2-phase-c
    content: "Фаза C: MegaLink / UartMegaAdapter"
    status: pending
  - id: wave2-phase-d
    content: "Фаза D: HeatPumpRegulator, перенос legacy_co5_*"
    status: pending
  - id: wave2-phase-e
    content: "Фаза E: ConfigBootstrap, BleProvisioning, safety/mode"
    status: pending
  - id: wave2-phase-f
    content: "Фаза F: закрепление, верификаторы, поле"
    status: pending
isProject: false
---

# План рефакторинга: классы по подсистемам (Wave 2)

## Контекст

План спринтов 1–6 ([refactor_full_sprints_1799b6e4.plan.md](refactor_full_sprints_1799b6e4.plan.md)) закрыт: есть `ApplicationCore`, `RuntimeScheduler`, адаптеры IO, `SafetyManager`/`ModeManager`, доменные сервисы и feature flags. **Осталось:** «колбаса» глобалов в `recup_124.ino`, свалка в `var.ino`, толстый legacy в `loop()`.

**Цель Wave 2:** каждая подсистема — **класс (или чёткий модуль)** с понятным API; `recup_124.ino` — wiring (`setup`/`loop` + минимум кода). Поведение на железе — паритет, если не зафиксировано иное.

## Целевые подсистемы → классы


| Подсистема                  | Класс / модуль                              | Источник сегодня                                    |
| --------------------------- | ------------------------------------------- | --------------------------------------------------- |
| Связь с Mega (Serial2)      | `MegaLink` или расширение `UartMegaAdapter` | `var.ino`: `send`*, `handleUart2`                   |
| Загрузка конфига при старте | `ConfigBootstrap`                           | `setup()` цепочка `readFile` + `ParseSet`, `initSD` |
| BLE / WiFi provisioning     | `BleProvisioning`                           | фрагменты в `recup_124.ino` до `writeFile`          |
| Главный контур ТН / HZ      | `HeatPumpRegulator` (координатор)           | `loop`: ветка `co == 5`, PID, `sR7`/comp2           |
| Остальное доменное          | Делегирование в существующие `*Service`     | Defrost/EEV/Airflow/Humidity — не дублировать       |
| Снимок состояния            | Расширение `SystemState` / `PlantSnapshot`  | глобалы `st`*, `sR`*, флаги                         |


## Команда (hr-agent)

Роли привязаны к файлам в `[.cursor/agents/](../agents/)`.

### Исполнители


| Роль                           | Мандат                                                        | Deliverables                                          | Агент                                     |
| ------------------------------ | ------------------------------------------------------------- | ----------------------------------------------------- | ----------------------------------------- |
| **Strangler / интеграция**     | Порядок выноса, границы модулей, merge, нет «большого взрыва» | Карта выноса, правила «кто кого зовёт»                | `lead-embedded-strangler-orchestrator.md` |
| **Runtime / ApplicationCore**  | Тонкий `loop`, `RuntimeScheduler`, точки init/tick            | Один стиль вызова подсистем из `g_app`                | `senior-core-runtime-refactorer.md`       |
| **Domain**                     | Регулятор, связь FSM/сервисов, перенос из `var.ino`           | `HeatPumpRegulator`, тонкие мосты к `Defrost`/`EEV`/… | `senior-domain-control-migrator.md`       |
| **IO & dispatch**              | Mega, MQTT, SD, при необходимости BLE как transport           | `MegaLink`, контракты кадров, буферы                  | `senior-io-adapter-dispatch-engineer.md`  |
| **Safety & mode**              | Инварианты при рефакторе границ                               | Таблица полномочий режим ↔ safety                     | `senior-safety-mode-architect.md`         |
| **Config / bootstrap**         | Единая загрузка и применение конфига                          | `ConfigBootstrap`: load → validate → apply            | `middle-config-governance-engineer.md`    |
| **Архитектурная документация** | ADR, карта подсистем                                          | `MODULE_MAP`, ADR по ownership состояния              | `embedded-architecture-doc-writer.md`     |


### Верификаторы (ворота)


| Ворота                     | Когда                     | Агент                                                                                  |
| -------------------------- | ------------------------- | -------------------------------------------------------------------------------------- |
| Поведенческий паритет      | После фаз B–D             | `verifier-behavioral-regression.md`                                                    |
| Safety не обходится        | После фаз D–E             | `verifier-safety-sync.md`                                                              |
| Defrost / EEV / компрессор | После domain-переносов    | `verifier-fsm-defrost-eev-sync.md`                                                     |
| Тайминг / блокировки / RAM | Конец каждой крупной фазы | `verifier-timing-jitter-watchdog.md`, при необходимости `embedded-resource-monitor.md` |
| Поле                       | Фаза F                    | `hardware-field-test-runner.md` (по необходимости)                                     |


**Оркестрация backlog:** лид — `lead-embedded-strangler-orchestrator`; верификаторы блокируют merge до закрытия чеклиста фазы.

## Фазы

### Фаза A — Границы и карта

- **Цели:** Зафиксировать список классов, владельцев полей (`SystemState` vs локальное состояние подсистемы), запрет циклических зависимостей.
- **Выход:** документ карты модулей + таблица «глобал → владелец»; без изменения поведения в коде (можно только комментарии).
- **Риски:** скрытые связи через `.ino` и `extern`.

### Фаза B — Strangler: wiring и tick

- **Цели:** Вся периодика через существующий `RuntimeScheduler` / `ApplicationCore`; из `loop` убрать дубли; `recup_124.ino` только вызовы.
- **Выход:** сборка OK, smoke-сценарии без регрессии; нет новых `delay()` на критическом пути.
- **Риски:** двойной tick, сдвиг периодов.

### Фаза C — IO: Mega (приоритет)

- **Цели:** `MegaLink` / адаптер: все `send`* и приём из `handleUart2`; domain не знает строк протокола.
- **Выход:** `var.ino` сокращён; буферы и блокировки задокументированы.
- **Риски:** RAM UART-буфера, блокирующие пути.

### Фаза D — Domain и регулятор

- **Цели:** Вынести тело главного регулятора из `loop` в класс; усилить `*Service`, убрать дубли с legacy.
- **Выход:** явный `HeatPumpRegulator::tick()` (или эквивалент); паритет логики HZ/EEV/defrost.
- **Риски:** порядок инициализации, float/state parity.

### Фаза E — Config bootstrap, BLE, safety/mode на границах

- **Цели:** `ConfigBootstrap` для цепочки SD в `setup`; BLE в отдельном модуле; safety/mode согласованы с новыми фасадами.
- **Выход:** один вход «применить конфиг»; согласованная матрица режимов.
- **Риски:** гонки MQTT vs Mega при смене режима.

### Фаза F — Закрепление

- **Цели:** остаточные глобалы, профилирование цикла, полевая проверка.
- **Выход:** верификаторы green; при необходимости runbook полевых тестов.

**Параллельно допустимо:** Фаза A (док) + инвентаризация связей; после стабилизации B — подготовка контрактов C и интерфейсов D. **Строго последовательно:** B перед полным D; E после того, как IO и domain опираются на одно состояние.

## Definition of Done (фаза)

1. Проект собирается.
2. Пройдены целевые проверки / сценарии для фазы.
3. Есть отметка верификатора или закрытый чеклист.
4. Обновлены карта модулей / ADR при смене границ.
5. Явно: «без изменения поведения» или перечислены намеренные отличия.

## Связанные артефакты

- **Полный состав команды и верификаторов:** [docs/WAVE2_TEAM_AND_VERIFIERS.md](../../docs/WAVE2_TEAM_AND_VERIFIERS.md)
- Статус оркестратора: [agent_orchestration_status.md](../../agent_orchestration_status.md)
- Сквад аналитиков (HR): [recup-124-qualified-analyst-squad.md](../agents/recup-124-qualified-analyst-squad.md)
- Handoff контекста: [recup-124-context-handoff.md](../agents/recup-124-context-handoff.md)

