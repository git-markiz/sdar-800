# recup_124 — Документация для AI-агентов

**Краткое описание:** Прошивка для ESP32, управляющая приточно-вытяжной установкой (ПВУ) с рекуператором и тепловым насосом. Связь с Arduino MEGA по UART; MQTT — для Home Assistant.

**Платформа:** ESP32 (Arduino framework).

**Верификация компиляции (для агентов):** Скрипт `compile.ps1` использует Arduino CLI. Установка: [arduino-cli](https://github.com/arduino/arduino-cli/releases) → `arduino-cli core update-index` → `arduino-cli core install esp32:esp32`. Если агенты запускаются в sandbox (Arduino CLI недоступен) — см. `docs/AGENT_COMPILE_SETUP.md` (Command Allowlist).

---

## 1. Назначение

Код реализует контроллер климата для ПВУ: задаёт целевую температуру притока, управляет компрессором (инверторным и/или асинхронным), электронным расширительным вентилем (EEV), вентиляторами, оттайкой испарителя, ТЭНами догрева и жалюзи. Данные с датчиков приходят с MEGA по UART; часть настроек и команд — по MQTT (Home Assistant), часть — с SD-карты и облачного сервера.

## Ключевые возможности

- **Режимы:** нагрев (modeHP=1), охлаждение (modeHP=2).
- **Управление:** компрессор (частота HZ1), EEV (шаги, адаптивный PID по перегреву), вентиляторы притока/вытяжки (fan_pr, fan_v), реле (sR1…sR14).
- **Датчики:** T0…T11 (наружная, испаритель, приток, конденсатор и др.), цифровые (давление PL/PH, проток, сеть), аналоговые (AI1–AI4).
- **Защиты:** жёсткая (flagZashita1), мягкая (flagZashita2), асинхронный компрессор (flagZashita3), обрыв датчиков (flagBreak).
- **Оттайка:** по разнице T3–T2 или по суммарному обмерзанию (checkDefrostNeeded(st4)); используется конечный автомат DefrostController (HEATING → PRE_DEFROST → … → HEATING). DefrostOutput маппится на HZ1, sR4, sR5, sR6, sR8, Flag_OttaikaON, cout8, а `dout.eevPosition` передаётся в `eev_controller.setDefrostTargetPosition(dout.eevPosition)`. `HZ1` от FSM применяется только при активном цикле оттайки (`isDefrosting`).
- **Интеграции:** WiFi, HTTP-сервер (отправка телеметрии, приём Set=), BLE (первичная настройка WiFi), MQTT (HA), SD (конфиги, OTA отключено).

---

## 2. Архитектура и структура файлов

### Структура проекта

```
recup_124 v2/
├── recup_124.ino          # Точка входа: глобальные переменные, setup(), loop()
├── var.ino                # UART (handleUart2), реле/EEV/компрессор (send*), workERV, защиты, оттайка, resetValues
├── communication.ino     # BLE, ParseSet (SD конфиги), WiFi, Send_data_to_server, OTA
├── local_config.ino      # Локальные значения по умолчанию (перезаписываются SD/сервером)
├── ha_integration.ino    # MQTT: init/reconnect, callback, send* (status, temps, fans, defrost, EEV, damper)
├── mqtt_config.h / .cpp  # Структура MQTTConfig, загрузка с SD (mqtt_config.txt)
├── ha_config.h           # Флаги HA, extern-переменные, прототипы HA/MQTT/airflow/humidity
├── airflow_system.ino    # Воздухообмен: updateAirflow, getSafeFanSpeed, handleAirflowCommands
├── humidity_control.ino  # Влажность: расчёт абсолютной влажности, режимы, handleHumidityCommands
├── eev_controller.h      # EEV: SensorData, ControlOutput, SystemState, EEVController, TrendAnalyzer
├── eev_controller.cpp    # Реализация EEV: состояния IDLE→STARTUP→STABILIZING→RUNNING, безопасность, PID
├── DefrostController.h  # Конечный автомат оттайки (HEATING→PRE_DEFROST→…→HEATING), вызывается в loop раз в 1 с
└── ha/
    ├── pvu_devices.yaml  # Home Assistant: device, mqtt entities (climate, number, sensor, switch)
    └── pvu_automations.yaml
```

### Взаимодействие модулей

```
                    ┌─────────────────────────────────────────────────────────┐
                    │                    recup_124.ino (loop)                  │
                    │  Таймеры: 166ms (co), 1s (защиты+UART), 5s (TЭН), 6s Wi-Fi, 10s MQTT, 100ms алгоритм │
                    └─────────────────────────────────────────────────────────┘
                                         │
         ┌───────────────────────────────┼───────────────────────────────┐
         ▼                               ▼                               ▼
  Serial2 (UART)                  EEV + Defrost                    MQTT (HA)
  handleUart2()                   workERV()                       mqttCallback()
  TempData/AnalogData/            eev_controller.update()         sendMQTTData()
  DigitalData/CompressorsData     defrost_controller.update()      updateAirflow()
         │                        sensors ← st0..st11, sR*, ...    updateHumidityCalculations()
         ▼                        eev_control.eev_correction
  sendRelaySet()                   → sendERV()
  sendDigitalOut()
  sendAnalogOUT()
  sendComp1(HZ1)
  sendERV(step)
         │
         ▼
  Arduino MEGA (реле, драйверы, датчики)
```

- **Логика управления:** в `loop()` по счётчику `co` (1..8) по очереди вызываются отправки на MEGA (реле, цифровые, аналог, компрессор, регулятор температуры, ERV, BLE). Регулятор температуры (GyverPID) считает HZ1 по st6 и T_goal; EEV вызывается в `workERV()` раз в секунду и использует `eev_controller.update(sensors, eev_control)`.
- **Данные:** температуры и флаги — глобальные (st0…st11, sR1…sR14, dig*, currentHz1 и т.д.). Они заполняются в `handleUart2()` из строк вида `TempData;...`, `AnalogData;...`, `DigitalData;...`, `CompressorsData;...`. Эти же переменные передаются в EEV и MQTT.

---

## 3. API и интерфейсы

### Модуль: `recup_124.ino` (глобальное состояние и loop)

| Элемент | Назначение |
|--------|------------|
| `setup()` | Serial 115200, Serial2 9600 (16/17), SD, BLE, local_config(), чтение конфигов с SD (stID, wifi, custom, eng_soft, eng_hard, heat_table, cool_table), при HA_MQTT_ENABLED — initWiFi/initMQTT, resetValues, readArduinoParams(), инициализация регуляторов и eev_controller. |
| `loop()` | Цикл по таймерам: 166 ms — отправки на MEGA (co 1..8), MQTT loop + sendMQTTData каждые 10 s, updateHumidityCalculations + updateAirflow каждые 10 s; 1 s — handleUart2, проверка защит и откат/STOP_OnFault, оттайка (DefrostController.update, маппинг DefrostOutput); 5 s — ТЭНы, проверка реверса; 100 ms — старт/стоп по SET_ON; 6 s — WiFi; Timer_to_server — Send_data_to_server. |

**Ключевые глобальные переменные (выборка):**  
`SET_ON`, `T_goal`, `modeHP`, `st0`…`st11`, `sR1`…`sR14`, `fan_pr`, `fan_v`, `currentHz1`, `HZ1`, `currentERV`, `startREG`, `Flag_OttaikaON`, `flagZashita1`/`2`/`3`, `Flag_Stop_OnFault`, `Permit_toStart`, `regulator`, `eev_controller`, `sensors`, `eev_control`.

---

### Модуль: `var.ino`

| Функция | Параметры | Возвращает | Действие |
|---------|-----------|------------|----------|
| `handleUart2()` | нет | void | Читает Serial2 до `\n`, парсит GParser по `;`. Обрабатывает: `AnalogData` → AI1–4, OverheatData, Mega_heap; `TempData` → st0–st11, flagBreak по 202; `DigitalData` → dig10–14; `CompressorsData` → currentHz1, cdrT, cdrI, setHz. При полном наборе flagArd=1. При count_Mega>150 — сброс MEGA по MEGA_RESET_PIN. |
| `sendRelaySet()` | нет | void | Формирует строку `RelaySet;sR1;...;sR14` (sR3 подменяется при manual_damper_control), выводит в Serial2. |
| `sendERV(int step)` | step — шаг коррекции EEV | void | Отправляет `erv;step;` в Serial2, обновляет erv_s. |
| `sendAnalogOUT()` | нет | void | Отправляет аналоговые выходы (fan_v, fan_pr, AnalogUstav4) в Serial2. |
| `sendComp1(int HZ1)` | HZ1 — целевая частота | void | Отправляет `COMP1;HZ1;com_speed;` в Serial2. |
| `workERV()` | нет | void | Раз в 1 s заполняет `sensors` из st0–st8, st6, currentHz1, SET_ON, modeHP, Flag_OttaikaON, T_goal, fan_v; вызывает `eev_controller.update(sensors, eev_control)`; если eev_control.eev_correction != 0 — sendERV(correction), currentERV += correction. |
| `resetValues()` | нет | void | Обнуляет co, cout7/8, count_STOP_OnFault, count_Otkat, sR1…sR14. |
| `readArduinoParams()` | нет | void | Ждёт flagArd, вызывая handleUart2() в цикле. |
| `checkDefrostNeeded(float refrigerant_temp)` | T4 (фреон низкого давления) | bool | True, если T4 < -0.5°C накапливалось 40 мин подряд; сброс при T4 ≥ -0.5°C в течение 5 мин. |
| `Ottaika_START()` | нет | void | Обёртка: defrost_controller.start() (для совместимости). |
| `Ottaika_STOP()` | нет | void | Обёртка: defrost_controller.stop(), сброс Flag_OttaikaON, sR4/sR5/sR6, TenPoddona. |
| `getStateName(SystemState)` | state | String | Русское имя состояния для логов/MQTT. |

**Формат UART (MEGA → ESP32):**  
Строки, завершаемые `\n`, поля через `;`.  
- `AnalogData;AI1;AI2;AI3;AI4;MegaStart;Mega_heap`  
- `TempData;st0;st1;...;st11`  
- `DigitalData;dig10;dig11;dig12;dig13;dig9;dig14`  
- `CompressorsData;currentHz1;?;cdrT;cdrI;cdrTm;setHz`

**Формат UART (ESP32 → MEGA):**  
- `RelaySet;sR1;sR2;...;sR14`  
- `erv;step;`  
- `analogOUT;s1;s2;s3;s4;`  
- `COMP1;HZ1;com_speed;`  
- `digitalOut;dig6;dig7;dig8;`

---

### Модуль: `eev_controller.cpp` / `eev_controller.h`

**Назначение:** Управление электронным расширительным вентилем по перегреву (SH = T2−T4) с конечным автоматом и адаптивной уставкой.

**Публичные методы EEVController:**

| Метод | Параметры | Возвращает | Действие |
|-------|-----------|------------|----------|
| `initialize()` | — | void | Сброс в IDLE, current_eev_position = config.idle_eev_position. |
| `update(sensors, output)` | SensorData, ControlOutput& | void | Обработка defrost_mode (вход/выход DEFROST), shouldTransitionToIdle, checkSafety → handleSafety; по current_state: handleIdle/Startup/Stabilizing/Running/Adapting/SAFETY_HOLD/DEFROST. Записывает output.eev_correction, eev_position. |
| `resetAdaptiveSettings(outdoor_temp)` | float | void | Пересчёт погодного коэффициента и установка adaptive.SH_opt (вызывается из setup при старте). |
| `setTargetSuperheat(sh)` | float | void | Ограничивает sh 4..15, пишет в adaptive.SH_opt и pid_superheat.setpoint. |
| `setLimits(min_pos, max_pos, max_step)` | int,int,int | void | config.eev_min/max, eev_max_step. |
| `getState()` | — | SystemState | Текущее состояние. |
| `forceState(new_state)` | SystemState | void | Принудительная смена состояния (из main при старте/останове/аварии). |
| `getCurrentEEVPosition()` | — | int | current_eev_position. |
| `getAdaptiveTargetSH()` | — | float | Текущая уставка SH (pid_superheat.setpoint). |
| `getCurrentSuperheat(sensors)` | SensorData | float | evaporator_out − refrigerant_out. |
| `isCompressorAllowedToChange(sensors)` | SensorData | bool | False в SAFETY_HOLD, ADAPTING, STABILIZING, FAULT — тогда основной loop не меняет HZ1. |

**Состояния (SystemState):**  
IDLE → STARTUP (по таблице 0–120 s) → STABILIZING (до стабильного SH ~1 мин) → RUNNING (PID). При опасном SH или Tконд: ADAPTING или SAFETY_HOLD (закрытие EEV + пауза 60 s). DEFROST — по флагу sensors.defrost_mode.

**Структуры:**  
- `SensorData`: evaporator_out (T2), refrigerant_out (T4), condenser_temp (T8), supply_air (T6), compressor_rpm, compressor_running, system_enabled, mode, defrost_mode, target_temp, outdoor_temp, ventilation_percent.  
- `ControlOutput`: eev_position, eev_correction, target_sh, state, status_message, safety_triggered, adaptive_target_sh.

---

### Модуль: `DefrostController.h`

**Назначение:** Конечный автомат оттайки, вызывается в `loop()` раз в 1 с при `SET_ON && Permit_Ottaika && TypeHP == 3 && FlagZashita_OK`. Цепочка состояний: HEATING → PRE_DEFROST → SWITCH_OVER → ACTIVE_DEFROST → DRAIN_BACK → POST_DEFROST_WAIT → HEATING.

**Публичные методы:**  
`start()` — запрос оттайки (вызывается при условии по T3–T2 или checkDefrostNeeded(st4)); `update(currentTime, input)` → DefrostOutput; `stop()` — принудительный выход (выключение/досрочное завершение); `getCurrentState()`.

**DefrostInput:** `indoorCoilTemp` = st6 (приток, внутренний теплообменник), `outdoorCoilTemp` = st4 (фреон/испаритель), `isCompressorRunning` = (currentHz1 > 0). Пороги в .h: окончание активной оттайки — `DEFROST_TERMINATION_TEMP` 12°C по outdoorCoilTemp; включение вентилятора после оттайки — `FAN_START_TEMP` 38°C по indoorCoilTemp.

**Маппинг DefrostOutput на железо:**  
- `compressorSpeed` → HZ1 (0 → 0, ≤30 → F1_min, ≥80 → F1_max, иначе линейная интерполяция), применяется только когда `isDefrosting=true` (вне цикла оттайки HZ1 ведёт основной регулятор);  
- `fourWayValve` → sR4; `indoorFan` → sR5; `outdoorFan` → sR6;
- `isDefrosting` / состояние FSM (`state != HEATING`) → Flag_OttaikaON (для MQTT sendDefrostData, airflow getSafeFanSpeed, eev_controller defrost_mode). В `POST_DEFROST_WAIT` флаг остаётся активным до перехода в `HEATING` для синхронизации с EEV;  
- ТЭН поддона sR8 и счётчик cout8 (для MQTT defrost/timer) — по Flag_OttaikaON: при входе в оттайку sR8=1, cout8 считает секунды; через 3 мин после окончания оттайки sR8=0 (TenPoddona_Millis, Flag_TenPoddona).  
- В отладке печатается SYNC-строка раз в 2 секунды: `Defrost state`, `Flag_OttaikaON`, `EEV state`.  
- **EEV в оттайке:** `DefrostController` задаёт целевую позицию EEV через `dout.eevPosition`, а `eev_controller` в состоянии `DEFROST` ведёт EEV к этой цели (в т.ч. 0/450 по фазам FSM).

**Совместимость:** В var.ino объявлены обёртки `Ottaika_START()` (вызов `defrost_controller.start()`) и `Ottaika_STOP()` (сброс FSM, sR4/sR5/sR6, TenPoddona). При SET_ON=false вызывается `defrost_controller.stop()`.

---

### Модуль: `ha_integration.ino` + `mqtt_config`

| Функция | Назначение |
|---------|------------|
| `initMQTT()` | setServer, setCallback, reconnectMQTT(), подписки на set/*. |
| `reconnectMQTT()` | Подключение как "Sundue_HP", подписка на set/power, set/mode, set/temperature, set/damper_control, set/airflow_*, set/humidity_*, sensors/humidity/*, sensors/temperature/*. |
| `mqttCallback(topic, payload, length)` | Разбор топиков: set/power → SET_ON, set/mode → modeHP, set/temperature → T_goal + regulator.setpoint, set/damper_control → manual_damper_*, set/airflow_* → handleAirflowCommands, set/humidity_* и sensors → handleHumidityCommands/processHumidityData. |
| `sendMQTTData()` | Публикация status, temperature/current|target, compressor/speed, power, mode; вызов sendTemperatureData, sendFanData, sendDefrostData, sendEEVData, sendDamperStatus, sendAirflowData, sendHumidityData. |

Конфиг MQTT: `mqtt_config.h` — структура MQTTConfig (server, port, user, password, base_topic, enabled). Загрузка с SD: `loadMQTTConfig()` в mqtt_config.cpp (файл `/mqtt_config.txt`, строки mqtt_server=..., mqtt_port=... и т.д.). В коде вызов loadMQTTConfig закомментирован — используются значения по умолчанию.

---

### Модуль: `airflow_system.ino`

| Функция | Описание |
|---------|----------|
| `getSafeFanSpeed(desired_speed)` | Ограничивает 20–100; при modeHP==1 и st2<5 или st0<-10 или Flag_OttaikaON поднимает минимум. |
| `updateAirflow()` | Целевой расход: при HUMIDITY_AUTO и валидных данных — calculateAirflowForHumidity(), иначе airflow_target_percent; safe_speed = getSafeFanSpeed; при airflow_auto_balance — fan_pr/v с учётом diff, иначе ± airflow_supply_exhaust_diff. |
| `calculateRealAirflow()` | 800 * (fan_pr+fan_v)/2/100 с коррекцией по разнице приток/вытяжка. |
| `handleAirflowCommands(topicStr, message)` | set/airflow_percent, set/airflow_diff, set/airflow_auto_balance → обновление переменных и updateAirflow(). |

---

### Модуль: `humidity_control.ino`

| Функция | Описание |
|---------|----------|
| `calculateAbsoluteHumidity(temperature, relative_humidity)` | Расчёт абсолютной влажности (г/м³). |
| `updateHumidityCalculations()` | Обновляет abs_humidity_inside/outside, humidity_data_valid, humidity_status. |
| `calculateAirflowForHumidity()` | В AUTO по влажности внутри/снаружи и целевым min/max возвращает процент воздухообмена (учёт hysteresis, airflow_min_health, airflow_max_limit). |
| `processHumidityData(sensor_name, value)` | Записывает humidity_inside, temperature_inside, humidity_outside, temperature_outside. |
| `handleHumidityCommands(topicStr, message)` | set/humidity_target_min|max, set/humidity_mode, set/humidity_hysteresis, set/airflow_min_health|max_limit. |

---

## 4. Потоки данных и состояние

### Основной цикл (loop)

1. **Каждые 166 ms:** по счётчику `co` (1..8): отправка на MEGA (RelaySet, digitalOut, analogOUT, COMP1, либо расчёт HZ1 регулятором и разрешение comp2, либо workERV, либо BLE). При BLE_permit — рассылка ssid/password по BLE.
2. **При HA_MQTT_ENABLED и wifi:** каждые 5 s проверка MQTT, reconnect при отключении, mqttClient.loop(); каждые 10 s — sendMQTTData(), updateHumidityCalculations(), updateAirflow().
3. **Каждую 1 s (после 10 s работы):** handleUart2(); сброс flagZashita1/2/3; проверка защит; при flagZashita1 — STOP_OnFault(); при flagZashita2 — откат; при flagZashita3 — sR8=0, таймер 60; блок оттайки: условия запуска (T3–T2 ≤ T3_T2_min или checkDefrostNeeded(st4)) → defrost_controller.start(); DefrostInput из st6, st4; defrost_controller.update() → применение DefrostOutput к sR4, sR5, sR6, Flag_OttaikaON, sR8, cout8 и установка цели EEV через `eev_controller.setDefrostTargetPosition(dout.eevPosition)`, а HZ1 от DefrostOutput применяется только при `isDefrosting=true`.
4. **Каждые 5 s:** ТЭНы по T0_min_to_Dogrev и dogrevT6 (regulator_T6 для st6).
5. **Каждые 5 s:** Проверка реверса modeHP vs modeHP_ONstart — при смене режима и currentHz1<3 перезагрузка ESP.
6. **Каждые 100 ms:** При SET_ON и currentHz1<=0 и FlagZashita_OK — первый старт (resetValues, sR3, ERV калибровка, startHP, Permit_Ottaika по режиму). При SET_ON==false — выключение (Permit_toStart=1, при полной остановке компрессора через 15 s — выключение вентиляторов/клапанов по TypeHP).
7. **Каждые 6 s:** Проверка WiFi, при отсутствии и wifi_permit — initWiFi; после 10 неудач — ESP.restart().
8. **По Timer_to_server (×1100 ms):** При wifi — Send_data_to_server() (HTTP GET с телеметрией, приём Set= и запись в SD, Confirm).

### Конечные автоматы

- **EEV:** IDLE → STARTUP → STABILIZING → RUNNING; при опасности → ADAPTING или SAFETY_HOLD; при defrost_mode (Flag_OttaikaON) → DEFROST. В DEFROST позиция EEV задаётся из DefrostController: каждую 1 с вызывается `eev_controller.setDefrostTargetPosition(dout.eevPosition)`; `handleDefrost()` ведёт EEV к этой позиции (в т.ч. 0 и 450 по фазам FSM). Переход в IDLE во время DEFROST/defrost_mode блокируется, чтобы не было раннего выхода из оттайки.
- **Оттайка (DefrostController):** при (T3–T2 ≤ T3_T2_min или checkDefrostNeeded(st4)) и состоянии HEATING → start(); каждую 1 с update(millis(), DefrostInput(st6, st4)) → DefrostOutput маппится на HZ1 (только при `isDefrosting`), sR4, sR5, sR6, Flag_OttaikaON, sR8, cout8 и на целевую позицию EEV (setDefrostTargetPosition). Окончание по температуре испарителя (st4 ≥ 12°C) или макс. 5 мин; затем DRAIN_BACK → POST_DEFROST_WAIT (вент при st6 ≥ 38°C или 20 с) → HEATING. В POST_DEFROST_WAIT `isDefrosting` сохраняется активным до перехода в HEATING для синхронизации с EEV. ТЭН поддона 3 мин после оттайки.

---

## 5. MQTT протокол

**Базовый топик:** из `mqttConfig.base_topic` (по умолчанию `sundue/sdar-800/`).

### Публикуемые топики (примеры)

| Топик | Формат | Частота | Описание |
|-------|--------|---------|----------|
| `.../status` | строка | 10 s | working / standby / cooling / defrost / fault |
| `.../temperature/current` | float | 10 s | st6 (приток) |
| `.../temperature/target` | int | 10 s | T_goal |
| `.../power` | ON/OFF | 10 s | SET_ON |
| `.../mode` | heat/cool | 10 s | modeHP |
| `.../compressor/speed` | int | 10 s | currentHz1 |
| `.../temperatures/outdoor` | float | 10 s | st0 |
| `.../temperatures/supply` | float | 10 s | st6 |
| `.../fans/supply/speed`, `.../fans/exhaust/speed` | int | 10 s | fan_pr, fan_v |
| `.../defrost/active` | ON/OFF | 10 s | Flag_OttaikaON |
| `.../defrost/state` | строка | 10 s | Состояние FSM: HEATING, PRE_DEFROST, SWITCH_OVER, ACTIVE_DEFROST, DRAIN_BACK, POST_DEFROST_WAIT |
| `.../defrost/outdoor_coil_temp` | float | 10 s | st4 (для отладки оттайки) |
| `.../defrost/indoor_coil_temp` | float | 10 s | st6 (для отладки оттайки) |
| `.../defrost/eev_target` | int | 10 s | Целевая позиция EEV от DefrostController |
| `.../eev/position` | int | 10 s | currentERV |
| `.../eev/superheat` | float | 10 s | st2−st4 |
| `.../eev/state` | строка | 10 s | getStateName(eev_controller.getState()) |
| `.../dampers/state` | OPEN/CLOSED | 10 s | жалюзи (с учётом manual_damper) |
| `.../airflow/target_percent`, `.../airflow/real_flow` | число | 10 s | воздухообмен |
| `.../humidity/inside`, `.../humidity/status` и др. | float/строка | 10 s | влажность |

### Подписываемые топики (команды)

| Топик | Данные | Эффект |
|-------|--------|--------|
| `.../set/power` | ON/OFF | SET_ON; при ON — Permit_toStart=true |
| `.../set/mode` | heat / cool | modeHP = 1 / 2 |
| `.../set/temperature` | число | T_goal, regulator.setpoint |
| `.../set/damper_control` | OPEN / CLOSED | manual_damper_control, manual_damper_state; OPEN=ручной открыт, CLOSED=авто |
| `.../set/defrost_control` | ON/OFF | ручное управление оттайкой: только при `modeHP==1` (heat); `ON` — старт `defrost_controller.start()` только если DefrostController в `HEATING` и выполняются `SET_ON && Permit_Ottaika && TypeHP==3 && FlagZashita_OK`; `OFF` — принудительный `defrost_controller.stop()` (останов) в `heat` |
| `.../set/airflow_percent` | 0–100 | airflow_target_percent, updateAirflow() |
| `.../set/airflow_diff` | -30…30 | airflow_supply_exhaust_diff |
| `.../set/humidity_target_min` | 20–50 | humidity_target_min |
| `.../set/humidity_target_max` | 40–70 | humidity_target_max |
| `.../set/humidity_mode` | auto / manual | HUMIDITY_AUTO / HUMIDITY_MANUAL |
| `.../set/humidity_hysteresis` | 1–5 | humidity_hysteresis |
| `.../sensors/humidity/inside` | float | processHumidityData("humidity_inside", value) |
| `.../sensors/temperature/inside` | float | processHumidityData("temperature_inside", value) |
| Аналогично outside | float | влажность/температура снаружи |

---

### Ручное управление оттайкой (HA)
В Home Assistant добавлен `switch` `Оттайка вручную (START/STOP)`:
- `state_topic`: `.../defrost/active` (отражает факт: идёт/не идёт)
- `command_topic`: `.../set/defrost_control`
- `payload_on: "ON"` — START
- `payload_off: "OFF"` — STOP

## 6. Конфигурация и настройки

### Источники настроек (приоритет)

1. **local_config.ino** — вызывается в setup() до чтения SD; задаёт значения по умолчанию (SET_ON, T_goal, modeHP, Timer_*, T*_min/max, F1_min/max, fan_pr/v, isT0–isT11, is_comp1/2, is_PLo, TypeHP, таблицы heat/cool, EEV/PID параметры).
2. **SD-карта:** при наличии файлов читаются и передаются в ParseSet(): `/stID.txt`, `/wifi.txt`, `/custom.txt`, `/eng_soft.txt`, `/eng_hard.txt`, `/heat_table.txt`, `/cool_table.txt`. Формат строки в файле — как первый токен в GParser (например `Cust;1;33;1`).
3. **Сервер (Send_data_to_server):** в ответе HTTP может прийти `Set=Cust;...` (или Eng_Soft, Eng_Hard, Heat_Table, Cool_Table) — тогда запись в соответствующий файл на SD и вызов ParseSet().

### Основные константы/переменные (local_config / Eng_Soft)

| Параметр | По умолчанию (пример) | Назначение |
|----------|------------------------|------------|
| SET_ON | 1 | Включено ли управление (можно менять по MQTT set/power). |
| T_goal | 33 | Целевая температура притока (°C). |
| modeHP | 1 | 1=нагрев, 2=охлаждение. |
| F1_min, F1_max | 30, 85 | Диапазон частоты компрессора (Гц или %). |
| fan_pr, fan_v | 50, 50 | Скорости притока/вытяжки (%). |
| T0_min, T4_min, T8_max, T6_max | -40, -14, 90, 50 | Пороги защит по температурам. |
| T3_T2_min | 2 | Порог разницы T3−T2 для запуска оттайки. |
| Timer_OttaikaSTART, Timer_OttaikaSTOP | 180, 10 | Таймеры оттайки (мин). |
| ERV_mode | 2 | 1=по таблице, 2=по перегреву (фактически используется workERV с eev_controller). |
| MQTT | mqtt_config.h / SD | server, port, user, password, base_topic, enabled. |

**Как менять:** через MQTT (power, mode, temperature, airflow, humidity, damper), через файлы на SD или через облачный сервер (Set= в ответе).

---

## 7. Терминология проекта

| Термин | Значение |
|--------|----------|
| **ПВУ** | Приточно-вытяжная установка. |
| **MEGA** | Arduino MEGA — опрос датчиков (T0–T11, давления, протока), вывод на реле и драйверы (компрессор, EEV, вентиляторы). |
| **EEV / ERV** | Электронный расширительный вентиль (шаги 0–~500; в коде currentERV, sendERV(step)). |
| **SH (суперперегрев)** | Перегрев фреона: T2−T4 (воздух после испарителя − фреон на выходе испарителя). |
| **Оттайка (Ottaika)** | Разморозка испарителя: 4-ходовой клапан (sR4), ТЭН поддона (sR8), компрессор на F1_min, таймеры и T2_onOttaika_max. |
| **flagZashita1** | Жесткая авария (давление, проток, сеть) — немедленный STOP_OnFault. |
| **flagZashita2** | Мягкая авария (T0, T4, T8 и т.д.) — откат частоты, затем при повторении STOP_OnFault. |
| **flagZashita3** | Авария асинхронного компрессора — запрет sR7 на время, затем разрешение через 60 с. |
| **sR1…sR14** | Реле (ТЭНы, жалюзи, 4-ходовой, вентиляторы, компрессор 2, поддон и др.). |
| **st0…st11** | Температуры: T0 наружная, T2 после испарителя, T3 до испарителя, T4 фреон низкое, T5 после рекуператора, T6 приток, T8 конденсатор и т.д. В оттайке: DefrostInput.indoorCoilTemp=st6, outdoorCoilTemp=st4; пороги 12°C (окончание) и 38°C (вент после оттайки) в DefrostController.h. |
| **HA** | Home Assistant; интеграция через MQTT. |

---

## 8. Мониторинг оттайки и сбор данных онлайн

### Serial
- При смене состояния FSM оттайки выводится строка: `Defrost FSM: <prev> -> <cur>` и запись в RaportFill.
- Для диагностики синхронизации печатается строка раз в 2 секунды: `SYNC Defrost=<state>, Flag_OttaikaON=<0/1>, EEV=<state>`.
- Остальной лог оттайки — по существующим сообщениям (запрос оттайки, ТЭН поддона).

### MQTT (раз в 10 s при sendDefrostData)
- `defrost/active` — ON/OFF (идёт ли оттайка).
- `defrost/state` — текущее состояние FSM: HEATING, PRE_DEFROST, SWITCH_OVER, ACTIVE_DEFROST, DRAIN_BACK, POST_DEFROST_WAIT.
- `defrost/timer`, `defrost/exhaust_temp`, `defrost/four_way_valve`, `defrost/drain_heater`, `defrost/supply_fan`, `defrost/exhaust_fan`.
- `defrost/outdoor_coil_temp` (st4), `defrost/indoor_coil_temp` (st6) — для отладки порогов окончания оттайки.
- `defrost/eev_target` — целевая позиция EEV от DefrostController (для сверки с eev/position).

### Как собирать и мониторить онлайн
1. **Home Assistant** — дашборд по топикам `.../defrost/*` и `.../eev/*`: сенсоры, история, автоматизации (например уведомление при ACTIVE_DEFROST или при ошибке).
2. **MQTT Explorer / MQTT.fx** — подписка на `sundue/sdar-800/#` для просмотра всех топиков в реальном времени при настройке и тестах.
3. **Node-RED** — подписка на `.../defrost/state` и `.../defrost/active`, запись в файл или БД (InfluxDB, SQLite), простой дашборд (графики st4, st6, длительность оттайки).
4. **Grafana + Telegraf** — Telegraf MQTT Consumer подписывается на топики, пишет в InfluxDB; Grafana — дашборд с графиками температур и состояний оттайки.
5. **Простой скрипт (Python/Node)** — подписка на base_topic, парсинг defrost/state и defrost/active, запись в CSV или лог с меткой времени для последующего разбора циклов оттайки на установке.

Рекомендация для первого теста на установке: Serial при смене состояния + MQTT Explorer для онлайн просмотра топиков; при необходимости добавить в HA сенсоры по `defrost/state` и `defrost/outdoor_coil_temp` для истории.

---

## 9. Известные проблемы и TODO

- Оттайка унифицирована на DefrostController (FSM); DefrostOutput применяется к sR4, sR5, sR6, Flag_OttaikaON, sR8, cout8 и к целевой позиции EEV (setDefrostTargetPosition); HZ1 от FSM применяется только в активном цикле оттайки (`isDefrosting=true`). EEVController в состоянии DEFROST ведёт EEV к этой позиции и не уходит в IDLE до завершения defrost_mode.
- loadMQTTConfig() не вызывается в setup — MQTT идёт с дефолтами из mqtt_config.h (в т.ч. пароль в коде).
- В eev_controller.cpp в checkSafety после проверки condenser_limit стоит `return false;`, из-за чего блок по тренду температуры конденсатора (строки ~457–493) не выполняется.
- OTA с сервера отключено (Update= в ответе только публикует system/update_blocked).
- Часть логики использует delay() (например при старте ERV 10 s и 5 s) — при желании можно вынести в таймеры.
- BLE отключается по таймеру (40 s без подключения или 180 s с подключением), затем разрешается WiFi — логика жёстко зашита в loop.

---

## 10. Инструкция для AI-агентов

Чтобы работать с этим кодом:

1. **Точка входа и основной цикл** — `recup_124.ino`: `setup()` и `loop()`. Вся временная логика завязана на `millis()` и счётчик `co`.
2. **Обмен с MEGA** — в `var.ino`: `handleUart2()` (приём), `sendRelaySet()`, `sendERV()`, `sendAnalogOUT()`, `sendComp1()` (передача). Формат — строки с `;` и `\n`.
3. **Логика EEV** — `eev_controller.cpp`: `update()`, состояния, безопасность, PID. Вход — глобальные st0–st8, st6, currentHz1, SET_ON, modeHP, Flag_OttaikaON, T_goal, fan_v; выход — `eev_control.eev_correction`, применяется в `workERV()` в var.ino.
4. **MQTT и HA** — `ha_integration.ino`: `mqttCallback()` обрабатывает команды; `sendMQTTData()` и вспомогательные send* публикуют состояние. Настройки топиков и сервера — `mqtt_config.h` и при необходимости SD `/mqtt_config.txt`.
5. **Воздухообмен и влажность** — `airflow_system.ino`, `humidity_control.ino`; вызываются из loop каждые 10 s; команды приходят в mqttCallback и маршрутируются в handleAirflowCommands / handleHumidityCommands.
6. **Все настройки по умолчанию** — `local_config.ino`; переопределение — SD (ParseSet в communication.ino) и сервер (Set= в Send_data_to_server).

**Типичные задачи:**

- **Добавить новый датчик с MEGA:** в handleUart2 добавить разбор нового типа строки и запись в глобальную переменную; при необходимости добавить в SensorData и MQTT send*.
- **Изменить логику управления компрессором/EEV:** основной регулятор и разрешение HZ1 — в loop() при co==5; EEV — eev_controller (eev_controller.cpp) и workERV() в var.ino.
- **Добавить MQTT-команду:** в mqttCallback по суффиксу топика обработать message и обновить переменные; при необходимости добавить топик в reconnectMQTT и описать в документации/HA yaml.
- **Изменить пороги защит:** константы в local_config / Eng_Soft (T0_min, T4_min, T8_max и т.д.) и проверки в блоке «Проверка срабатываний защиты» в loop (var.ino / recup_124.ino).
- **Оттайка (DefrostController):** уже подключена в loop (1 s): DefrostInput из st6 (indoorCoilTemp), st4 (outdoorCoilTemp); DefrostOutput → sR4, sR5, sR6, Flag_OttaikaON, sR8, cout8, а `dout.compressorSpeed → HZ1` только при `isDefrosting=true`; `setDefrostTargetPosition(dout.eevPosition)` задаёт цель EEV.

Документ можно сохранять как DOCS.md или использовать как основу для README.md в корне проекта.
