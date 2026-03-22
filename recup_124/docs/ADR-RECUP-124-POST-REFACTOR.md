# ADR-RECUP-124: Пост-рефакторинг архитектуры (S1–S6)

**Статус:** Принято  
**Дата:** 2026-03-22  
**Контекст:** Завершение Strangler-рефакторинга recup_124 на базе ESP32.

---

## 1. Context

### 1.1 Исходная проблема

Проект recup_124 — прошивка для рекуператора/теплового насоса с управлением компрессором, EEV (электронный расширительный вентиль), оттайкой и интеграцией с MEGA-контроллером по UART, MQTT/Home Assistant и SD-конфигурации. Архитектура до рефакторинга:

- Монолитный `loop()` (~800+ строк) с множественными блоками `if (millis() - previousMillis* >= …)`
- Размазанная логика защит по всему коду
- Прямое изменение глобальных переменных из UART/MQTT callbacks
- Блокирующие `delay()` (до ~45 с при EEV init и shutdown)
- Смешение слоёв: доменная логика, I/O, конфигурация и FSM в общих файлах

### 1.2 Ограничения

- Сохранить Arduino-базу (`.ino`, Arduino CLI) без перехода на другую build-систему
- Не ломать текущее поведение — поэтапная миграция с feature flags
- Поддержка ESP32, MEGA UART, SD, MQTT, BLE

### 1.3 Стратегия

**Strangler Fig Pattern:** поэтапный вертикальный рефакторинг по 6 спринтам с gate-верификацией (A: behavioral, B: safety/sync, C: timing/resource, D: contracts).

---

## 2. Key Decisions

### 2.1 ApplicationCore и TaskScheduler (S1)

**Решение:** Введён каркас `ApplicationCore` + `TaskScheduler` как orchestration-слой.

| Компонент   | Роль |
|-------------|------|
| `ApplicationCore` | Единая точка входа: `init()`, `tick()`, делегирование в IO/Safety/Mode/Domain |
| `TaskScheduler`  | Периодические задачи (до 16 слотов, `addPeriodicTask(period_ms, callback)`) |
| `SystemState`    | Типизированное состояние (SystemMode, CompressorState, SafetyFlags) |

**Расположение:** `src/application_core.{h,cpp}`, `src/task_scheduler.{h,cpp}`, `src/system_state.h`

**Последствия:**
- `recup_124.ino` вызывает только `g_app.init()` в setup и `g_app.tick(now_ms)` в loop
- TaskScheduler — внутренний член ApplicationCore; прямой доступ `g_scheduler` оставлен для совместимости
- SystemState пока дублирует глобалы (legacy bridge сохраняет синхронизацию)

### 2.2 RuntimeScheduler (S6)

**Решение:** Добавлен `RuntimeScheduler`, расширяющий TaskScheduler для выноса блокирующих delay в state machine.

| Компонент        | Роль |
|------------------|------|
| `RuntimeScheduler` | Регистрирует периодические задачи (safety, defrost, TEN, WiFi, server, EEV init, shutdown) |
| EEVInitState     | IDLE → CLOSING → WAITING_CLOSE → OPENING → WAITING_OPEN → COMPLETE |
| ShutdownState    | IDLE → WAITING_FIRST_DELAY → PUMP_IN_OFF → WAITING_SECOND_DELAY → PUMP_OUT_OFF → COMPLETE |

**Расположение:** `src/runtime_scheduler.{h,cpp}`

**Последствия:**
- EEV init и shutdown выполняются без блокирующего delay
- Периоды задач задокументированы в `docs/S6_SCHEDULER_PERIOD_TABLE.md`
- На S6 Gate: NO-GO (blocking findings B1–B5), remediation handoff в `docs/S6_REMEDIATION_HANDOFF.md`

### 2.3 IO Adapters (S2)

**Решение:** UART, MQTT и SD-конфиг вынесены в адаптеры с единым command dispatch.

| Компонент         | Роль |
|-------------------|------|
| `UartMegaAdapter` | Парсинг TempData/AnalogData/DigitalData/CompressorsData, публикация команд |
| `MqttAdapter`     | Обработка MQTT set/* через единый callback |
| `SdConfigAdapter` | Чтение/сохранение custom, eng_soft, eng_hard, heat_table, cool_table |
| `CommandDispatcher` | Применение ExternalCommand/ControlIntent к состоянию |
| `CommandTrace`    | Трассировка для behavioral comparison (FF_S2_TRACE_COMPARE) |

**Расположение:** `src/io/*.{h,cpp}`

**Последствия:**
- Внешние каналы не пишут состояние напрямую; только через dispatcher
- Feature flags по умолчанию 0 — legacy пути остаются активными

### 2.4 Safety и Mode Managers (S3)

**Решение:** Централизованы SafetyManager и ModeManager с типизированными контрактами.

| Компонент        | Роль |
|------------------|------|
| `SafetyManager`   | Типы отказов (SafetyFaultType), приоритеты (SafetyPriority), действия (SafetyAction) |
| `ModeManager`     | Режимы HVAC (OFF/HEAT/COOL/DEFROST/FAULT), таблица переходов (ModeTransitionReason/Result) |
| `safety_mode_contracts.h` | SafetyFault, ModeState, матрица приоритетов и допустимых переходов |

**Расположение:** `src/safety/safety_manager.{h,cpp}`, `src/mode/mode_manager.{h,cpp}`, `src/contracts/safety_mode_contracts.h`

**Последствия:**
- Shadow mode: при FF=0 логика защит и режимов остаётся в legacy loop; при FF=1 — через менеджеры
- ApplicationCore предоставляет `reportSafetyFault()`, `requestModeChange()`, `hasCriticalSafetyFault()`, `getCurrentSystemMode()`

### 2.5 Domain Services (S4)

**Решение:** Доменная логика инкапсулирована в сервисы с legacy shims.

| Сервис            | Роль |
|-------------------|------|
| `DefrostService`  | Обёртка над DefrostController FSM |
| `EevService`      | Обёртка над EEVController, DTO для позиции/состояния |
| `CompressorService` | Лимиты HZ (чистые функции в заголовке) |
| `AirflowService`  | Политика вентиляции (AirflowPolicySnapshot) |
| `HumidityService` | Политика влажности (HumidityPolicySnapshot) |
| `domain_registry_init()` | Инициализация при FF_S4_DOMAIN_LAYER |

**Shims (FF_S4_* = 0 → legacy):**
- `defrost_legacy_shim.h`: DEFROST_GET_STATE, DEFROST_START, DEFROST_STOP, DEFROST_UPDATE
- `eev_legacy_shim.h`: EEV_GET_STATE, EEV_SET_DEFROST_TARGET_POSITION, EEV_IS_COMPRESSOR_ALLOWED, COMPRESSOR_SET_HZ, EEV_GET_POSITION
- `compressor_legacy_shim.h`: COMPRESSOR_SET_HZ (прямая запись HZ1)

**Расположение:** `src/domain/*.{h,cpp}`, `src/domain/contracts/domain_service_contracts.h`

**Последствия:**
- Доменные модули не вызывают Serial2/MQTT напрямую
- Контракты (AirflowPolicySnapshot, HumidityPolicySnapshot, CompressorLimits) заморожены

### 2.6 ConfigStore и Precedence (S5)

**Решение:** Единая схема конфигурации и политика приоритетов источников.

| Правило | Описание |
|---------|----------|
| Схема   | `defaults < SD < runtime command` |
| Namespaces | Cust (custom.txt), Eng_Soft (eng_soft.txt), Eng_Hard (eng_hard.txt), heat_table, cool_table |
| Валидация | Clamp к [min,max]; invalid values не применяются, last_valid/дефолт fallback |
| S5 scope | Документация только; код не менялся |

**Расположение:** `docs/S5_CONFIG_STORE_SCHEMA.md`, `docs/S5_PRECEDENCE_POLICY.md`; реализация — legacy ParseSet + SdConfigAdapter при FF_S2_CONFIG_ADAPTER

### 2.7 Feature Flags

| Флаг | Слой | Дефолт | Влияние |
|------|------|--------|---------|
| `FF_S2_UNIFIED_DISPATCH` | IO | 0 | Command dispatcher |
| `FF_S2_TRACE_COMPARE` | IO | 0 | Трассировка команд для сравнения |
| `FF_S2_UART_ADAPTER` | IO | 0 | UartMegaAdapter вместо handleUart2Legacy |
| `FF_S2_MQTT_ADAPTER` | IO | 0 | MqttAdapter вместо mqttCallbackLegacy |
| `FF_S2_CONFIG_ADAPTER` | IO | 0 | SdConfigAdapter вместо parseSetLegacy |
| `FF_S3_SAFETY_MANAGER` | Safety | 0 | SafetyManager shadow mode |
| `FF_S3_MODE_MANAGER` | Mode | 0 | ModeManager shadow mode |
| `FF_S3_TRACE_COMPARE` | Safety/Mode | 0 | Трассировка safety/mode |
| `FF_S4_DOMAIN_LAYER` | Domain | 0 | domain_registry_init, фасады |
| `FF_S4_DEFROST_SERVICE` | Domain | 0 | DefrostService вместо defrost_controller |
| `FF_S4_EEV_SERVICE` | Domain | 0 | EevService вместо eev_controller |
| `FF_S4_COMPRESSOR_SERVICE` | Domain | 0 | CompressorService вместо HZ1 |
| `FF_S4_AIRFLOW_SERVICE` | Domain | 0 | AirflowService |
| `FF_S4_HUMIDITY_SERVICE` | Domain | 0 | HumidityService |

**При дефолтах = 0:** поведение эквивалентно до рефакторинга; новый путь включён только при явной установке флагов.

---

## 3. Consequences

### 3.1 Положительные

- Чёткое разделение слоёв: bootstrap → orchestration → domain → IO → safety/mode
- Внешние входы проходят через единую модель команд
- Блокирующие delay заменены state machine (EEV init, shutdown)
- Конфигурация документирована схемой и precedence
- Аварийная логика и режимы имеют типизированные контракты
- Feature flags позволяют поэтапно включать новый путь без «большого взрыва»

### 3.2 Отрицательные и риски

- **Дублирование состояния:** SystemState и глобалы синхронизируются через legacy_bridge; риск рассинхрона
- **S6 NO-GO:** Compile (B1), timing (B2), migration (B3), behavioral (B4/B5) — требуется remediation
- **Объём loop:** Целевые ~100 строк не достигнуты; ~746 строк (по S6_REMEDIATION_HANDOFF)
- **Память:** +256 bytes (RuntimeScheduler) — приемлемо для ESP32

### 3.3 Открытые вопросы

- Полное удаление legacy после стабилизации S6
- Включение FF_S2/S3/S4 по одному контуру с повторной верификацией
- Перенос humidity/airflow в SD (расширение eng_soft или отдельный файл)

---

## 4. References

### Plan и Runbook

- Plan: [`.cursor/plans/refactor_full_sprints_1799b6e4.plan.md`](../.cursor/plans/refactor_full_sprints_1799b6e4.plan.md)
- Runbook: [`.cursor/plans/agent_orchestration_runbook.md`](../.cursor/plans/agent_orchestration_runbook.md)
- Status: `agent_orchestration_status.md`

### Sprint Briefs

- S4: `docs/SPRINT_4_BRIEF.md`
- S4 Executor Handoff: `docs/S4_EXECUTOR_HANDOFF.md`
- S5 Executor Handoff: `docs/S5_EXECUTOR_HANDOFF.md`
- S6 Executor Handoff: `docs/S6_EXECUTOR_HANDOFF.md`

### Gate Decisions

| Sprint | Gate | Артефакт |
|--------|------|----------|
| S1 | GO | — |
| S2 | GO | — |
| S3 | GO | — |
| S4 | GO | `docs/S4_GATE_DECISION_GO_2026-03-22.md` |
| S5 | GO | `docs/S5_GATE_DECISION.md` |
| S6 | NO-GO | `docs/S6_REMEDIATION_HANDOFF.md` |

### Дополнительные артефакты

- `docs/S5_CONFIG_STORE_SCHEMA.md`, `docs/S5_PRECEDENCE_POLICY.md`
- `docs/S6_CORE_ARCHITECTURE_MAP.md`, `docs/S6_SCHEDULER_PERIOD_TABLE.md`
- `docs/S4_DOMAIN_MIGRATION_REPORT.md`, `docs/S4_FSM_SYNC_VERIFICATION.md`
