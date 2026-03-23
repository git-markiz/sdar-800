# MODULE_MAP — Карта модулей recup_124

**Версия:** Post-refactor S1–S6 + Wave 2 (B1)  
**Дата:** 2026-03-22

---

## 1. Слои архитектуры

```
┌─────────────────────────────────────────────────────────────────┐
│  L0: BOOTSTRAP (recup_124.ino, var.ino, communication.ino,     │
│      ha_integration.ino, DefrostController.h, eev_controller)   │
└───────────────────────────┬─────────────────────────────────────┘
                            │
┌───────────────────────────▼─────────────────────────────────────┐
│  L1: ORCHESTRATION (ApplicationCore, TaskScheduler,             │
│      RuntimeScheduler, SystemState)                              │
└───────────────────────────┬─────────────────────────────────────┘
                            │
┌───────────────────────────▼─────────────────────────────────────┐
│  L2: DOMAIN (DefrostService, EevService, CompressorService,      │
│      AirflowService, HumidityService, legacy shims)              │
└───────────────────────────┬─────────────────────────────────────┘
                            │
┌───────────────────────────▼─────────────────────────────────────┐
│  L3: IO (UartMegaAdapter, MqttAdapter, SdConfigAdapter,          │
│      CommandDispatcher, ExternalCommand)                         │
└───────────────────────────┬─────────────────────────────────────┘
                            │
┌───────────────────────────▼─────────────────────────────────────┐
│  L4: SAFETY & MODE (SafetyManager, ModeManager)                 │
└─────────────────────────────────────────────────────────────────┘
```

---

## 2. Модули по слоям

### L0: Bootstrap

| Модуль | Файл(ы) | Роль |
|--------|---------|------|
| Точка входа | `recup_124.ino` | setup(), loop(), вызов g_app.init/tick, g_runtime_scheduler.init/tick |
| Глобальное состояние | `var.ino` | Параметры, датчики, реле, таймеры (previousMillis*, co, st0–st12, sR1–sR14) |
| UART/HTTP | `communication.ino` | handleUart2Legacy, ParseSet, readFile, отправка UART |
| MQTT/HA | `ha_integration.ino` | initMQTT, mqttCallbackLegacy, публикация состояний |
| Defrost FSM | `DefrostController.h` | DefrostController, DefrostState, DefrostInput/Output |
| EEV PID | `eev_controller.{h,cpp}` | EEVController, GyverPID, позиция EEV |

**Зависимости:** Arduino, WiFi, MQTT, SD, Serial2, BLE; включает `src/application_core.h`, `src/runtime_scheduler.h`, domain shims.

---

### L1: Orchestration

| Модуль | Файл | Роль |
|--------|------|------|
| ApplicationCore | `src/application_core.{h,cpp}` | init(), tick(), processUart/Mqtt/ConfigUpdate, processSafetyChecks, processModeManagement |
| TaskScheduler | `src/task_scheduler.{h,cpp}` | addPeriodicTask(), tick() — до 16 слотов |
| RuntimeScheduler | `src/runtime_scheduler.{h,cpp}` | Регистрация задач (safety, defrost, TEN, WiFi, server, EEV init, shutdown), state machine EEV/shutdown |
| SystemState | `src/system_state.h` | SystemMode, CompressorState, SafetyFlags, SystemState::reset(), isOperational() |
| LegacyBridge | `src/legacy_bridge.{h,cpp}` | bridge_updateHumidityCalculations, bridge_updateAirflow, bridge_sendMQTTData, bridge_reconnectMQTT |

**Зависимости:** `system_state.h`, `task_scheduler.h`, `io_feature_flags.h`, `safety_mode_feature_flags.h`, `domain_feature_flags.h`, contracts, IO/Safety/Mode headers (при FF).

---

### L2: Domain

| Модуль | Файл | Роль |
|--------|------|------|
| DomainRegistry | `src/domain/domain_registry.{h,cpp}` | domain_registry_init() |
| DefrostService | `src/domain/defrost_service.{h,cpp}` | Обёртка DefrostController |
| EevService | `src/domain/eev_service.{h,cpp}` | Обёртка EEVController |
| CompressorService | `src/domain/compressor_service.h` | Лимиты HZ, чистые функции |
| AirflowService | `src/domain/airflow_service.{h,cpp}` | AirflowPolicySnapshot |
| HumidityService | `src/domain/humidity_service.{h,cpp}` | HumidityPolicySnapshot |
| Defrost shim | `src/domain/defrost_legacy_shim.h` | DEFROST_* макросы → legacy или service |
| EEV shim | `src/domain/eev_legacy_shim.h` | EEV_*, COMPRESSOR_* макросы |
| Compressor shim | `src/domain/compressor_legacy_shim.h` | COMPRESSOR_SET_HZ |
| Domain contracts | `src/domain/contracts/domain_service_contracts.h` | AirflowPolicySnapshot, HumidityPolicySnapshot, CompressorLimits |

**Зависимости:** DefrostController, EEVController, глобалы (через shims); domain_contracts.

---

### L3: IO

| Модуль | Файл | Роль |
|--------|------|------|
| CommandDispatcher | `src/io/command_dispatcher.{h,cpp}` | Применение команд к состоянию |
| CommandTrace | `src/io/command_trace.{h,cpp}` | Трассировка при FF_S2_TRACE_COMPARE |
| ExternalCommand | `src/io/external_command.{h,cpp}` | ExternalCommand, ControlIntent |
| UartMegaAdapter | `src/io/uart_mega_adapter.{h,cpp}` | Парсинг UART, dispatch |
| MqttAdapter | `src/io/mqtt_adapter.{h,cpp}` | MQTT callback → dispatcher |
| SdConfigAdapter | `src/io/sd_config_adapter.{h,cpp}` | SD read/write, ConfigFileType |
| IntegrationHooks | `src/io/io_integration_hooks.{h,cpp}` | Связки с legacy |
| IO feature flags | `src/io/io_feature_flags.h` | FF_S2_* |

**Зависимости:** ApplicationCore (или extern state), contracts; Serial2, SD, PubSubClient (через legacy).

---

### L4: Safety & Mode

| Модуль | Файл | Роль |
|--------|------|------|
| SafetyManager | `src/safety/safety_manager.{h,cpp}` | reportFault, tick, hasCriticalFault |
| ModeManager | `src/mode/mode_manager.{h,cpp}` | requestModeChange, tick, getCurrentMode |
| Safety/Mode contracts | `src/contracts/safety_mode_contracts.h` | SafetyFaultType, HvacSystemMode, ModeTransition*, getSafetyPriority, isModeTransitionAllowed |
| Safety/Mode feature flags | `src/safety_mode_feature_flags.h` | FF_S3_* |

**Зависимости:** contracts; ApplicationCore (инициализация, tick).

---

## 3. Include-граф (упрощённый)

```
recup_124.ino
├── src/application_core.h
│   ├── system_state.h
│   ├── task_scheduler.h
│   ├── io/io_feature_flags.h
│   ├── safety_mode_feature_flags.h
│   ├── domain/domain_feature_flags.h
│   ├── io/command_dispatcher.h, uart_mega_adapter.h, mqtt_adapter.h, sd_config_adapter.h  [FF_S2_UNIFIED_DISPATCH]
│   ├── contracts/safety_mode_contracts.h
│   └── safety/safety_manager.h, mode/mode_manager.h  [FF_S3_*]
├── src/runtime_scheduler.h
│   └── task_scheduler.h
├── eev_controller.h
├── DefrostController.h
├── src/domain/defrost_legacy_shim.h
├── src/domain/eev_legacy_shim.h
└── src/domain/compressor_legacy_shim.h
```

**Обратные зависимости (от domain к IO):** Нет — domain не включает Serial2/MQTT; только через legacy_bridge и shims.

---

## 4. Feature Flags и пути выполнения

### Сводка флагов

| Флаг | Файл | Дефолт | Влияние на путь |
|------|------|--------|-----------------|
| FF_S2_UNIFIED_DISPATCH | io_feature_flags.h | 0 | initIOAdapters: dispatcher/adapters vs legacy |
| FF_S2_UART_ADAPTER | io_feature_flags.h | 0 | processUartData: g_uart_adapter vs handleUart2Legacy |
| FF_S2_MQTT_ADAPTER | io_feature_flags.h | 0 | processMqttData: g_mqtt_adapter vs mqttCallbackLegacy |
| FF_S2_CONFIG_ADAPTER | io_feature_flags.h | 0 | processConfigUpdate: g_config_adapter vs parseSetLegacy |
| FF_S3_SAFETY_MANAGER | safety_mode_feature_flags.h | 0 | processSafetyChecks, reportSafetyFault, hasCriticalSafetyFault |
| FF_S3_MODE_MANAGER | safety_mode_feature_flags.h | 0 | processModeManagement, requestModeChange, getCurrentSystemMode |
| FF_S4_DOMAIN_LAYER | domain_feature_flags.h | 0 | initDomainLayer → domain_registry_init |
| FF_S4_DEFROST_SERVICE | domain_feature_flags.h | 0 | defrost_legacy_shim: DefrostService vs defrost_controller |
| FF_S4_EEV_SERVICE | domain_feature_flags.h | 0 | eev_legacy_shim: EevService vs eev_controller |
| FF_S4_COMPRESSOR_SERVICE | domain_feature_flags.h | 0 | compressor_legacy_shim |
| FF_S4_AIRFLOW_SERVICE | domain_feature_flags.h | 0 | AirflowService |
| FF_S4_HUMIDITY_SERVICE | domain_feature_flags.h | 0 | HumidityService |

### Путь при дефолтах (все FF=0)

```
loop()
  → g_app.tick(now_ms)
      → scheduler_.tick()  [TaskScheduler внутри ApplicationCore]
      → processSafetyChecks()   → no-op (legacy)
      → processModeManagement() → no-op (legacy)
  → g_runtime_scheduler.tick(now_ms)
      → taskMainSecondary (166 ms): co 1–7, co==5 → legacy_co5_main_regulator_tick(); конец → legacy_ble_notify_tick_166ms()
      → taskSafetyCheck, taskDefrostFSM, taskTENControl, ...
  → (Wave2-B1) второй guard 166 ms в loop удалён — см. docs/WAVE2_INTERFACE_CONTRACT.md
```

**UART/MQTT:** Вызываются из loop/communication.ino через `g_app.processUartData()`, `g_app.processMqttData()` — внутри `handleUart2Legacy` / `mqttCallbackLegacy`.

### Путь при FF_S2_UNIFIED_DISPATCH=1

- initIOAdapters: g_command_dispatcher, g_uart_adapter, g_mqtt_adapter, g_config_adapter
- processUartData → g_uart_adapter.processIncoming() (если FF_S2_UART_ADAPTER)
- processMqttData → g_mqtt_adapter.processCallback() (если FF_S2_MQTT_ADAPTER)

### Путь при FF_S4_DOMAIN_LAYER=1

- init(): domain_registry_init()
- defrost_legacy_shim: DEFROST_* → g_defrost_service (если FF_S4_DEFROST_SERVICE)
- eev_legacy_shim: EEV_*, COMPRESSOR_* → g_eev_service, g_compressor_service

---

## 5. Ownership и зоны ответственности

| Зона | Ответственный модуль | Контракт |
|------|----------------------|----------|
| Тайминг 166 ms / co | RuntimeScheduler::taskMainSecondary | WAVE2_INTERFACE_CONTRACT G4 |
| Тайминг прочий в loop | recup_124.ino + RuntimeScheduler | S6_SCHEDULER_PERIOD_TABLE |
| Состояние защит | SafetyManager / legacy (var.ino) | safety_mode_contracts |
| Режимы HVAC | ModeManager / legacy | safety_mode_contracts |
| Defrost FSM | DefrostController + DefrostService/shim | DefrostInput/Output |
| EEV позиция | EEVController + EevService/shim | eev_controller API |
| Компрессор HZ | CompressorService/shim, HZ1 | CompressorLimits |
| Конфигурация | ParseSet + SdConfigAdapter | S5_CONFIG_STORE_SCHEMA |
| Внешние команды | CommandDispatcher / legacy | ExternalCommand, ControlIntent |

---

## 6. Ссылки

- ADR: `docs/ADR-RECUP-124-POST-REFACTOR.md`
- План: `.cursor/plans/refactor_full_sprints_1799b6e4.plan.md`
- S6 Architecture: `docs/S6_CORE_ARCHITECTURE_MAP.md`
- S6 Scheduler: `docs/S6_SCHEDULER_PERIOD_TABLE.md`
- S5 Schema: `docs/S5_CONFIG_STORE_SCHEMA.md`
- S4 Brief: `docs/SPRINT_4_BRIEF.md`
- Runbook: `.cursor/plans/agent_orchestration_runbook.md`
- Status: `agent_orchestration_status.md`
- Wave 2 contract: `docs/WAVE2_INTERFACE_CONTRACT.md`
- Wave 2 plan: `.cursor/plans/subsystem_class_refactor_wave2.plan.md`
- Wave 2 team + verifiers: `docs/WAVE2_TEAM_AND_VERIFIERS.md`
