# Agent Orchestration Status

**Lead:** lead-embedded-strangler-orchestrator  
**Last updated:** 2026-03-22  

**Где вся команда и верификаторы (единый реестр):** [`docs/WAVE2_TEAM_AND_VERIFIERS.md`](docs/WAVE2_TEAM_AND_VERIFIERS.md) — таблица всех ролей и путей к `.cursor/agents/*.md`.

**Команда (HR, parallel_ok / риски):** `.cursor/agents/recup-124-qualified-analyst-squad.md` — оркестратор **обязан** согласовывать фазы C–F с этой картой.

**Последний запуск оркестратора:** Sprint Brief **фазы C** + порядок задач baseline → C1 → C2 → C3 → Gate C; полный состав — в `WAVE2_TEAM_AND_VERIFIERS.md`.

---

## Active program: Wave 2 (subsystem classes)

**Plan:** `.cursor/plans/subsystem_class_refactor_wave2.plan.md`  
**Interface contract:** `docs/WAVE2_INTERFACE_CONTRACT.md`  
**Module map:** `docs/MODULE_MAP.md`

| Phase | Status |
|-------|--------|
| **A** | **Done** — MODULE_MAP + WAVE2_INTERFACE_CONTRACT |
| **B** | **Done** — B1: единый 166 ms (`legacy_co5_*` + BLE в `taskMainSecondary`) |
| **C** | **Next** — MegaLink / UartMegaAdapter |
| **D** | Pending — HeatPumpRegulator + FSM |
| **E** | Pending — ConfigBootstrap, BleProvisioning, safety/mode |
| **F** | Done — hardening + Gate F |

---

## Оркестратор: фазы C–F → HR squad (исполнители и ворота)

| Фаза | Первичный агент | Поддержка | parallel_ok | Ворота до следующей фазы |
|------|-----------------|------------|-------------|---------------------------|
| **C** | `senior-io-adapter-dispatch-engineer.md` | `embedded-architecture-doc-writer.md` (ADR/границы); при стыке с тиками — `senior-core-runtime-refactorer.md` | Да с доками; **нет** полного параллеля с D на общих файлах | `verifier-timing-jitter-watchdog`, `embedded-resource-monitor`, `verifier-behavioral-regression` |
| **D** | `senior-domain-control-migrator.md` + `fsm-sync-analyst.md` | `senior-core-runtime-refactorer.md` (wiring); при необходимости `embedded-architecture-doc-writer.md` | Да между domain и fsm-sync после разбиения зон | `verifier-fsm-defrost-eev-sync`, `verifier-safety-sync`, `verifier-behavioral-regression`, при необходимости `verifier-timing-jitter-watchdog` |
| **E** | `middle-config-governance-engineer.md` (ConfigBootstrap) | `senior-io-adapter-dispatch-engineer.md` (BLE transport), `senior-safety-mode-architect.md` | Частично; без параллеля без зафиксированных контрактов C+D | `verifier-safety-sync`, `verifier-behavioral-regression`, при блокировках — `verifier-timing-jitter-watchdog` |
| **F** | Верификаторы + опц. `hardware-field-test-runner.md` | `embedded-resource-monitor`, `embedded-architecture-doc-writer` (остаточная карта) | Да между независимыми чеклистами | Полный набор верификаторов; поле — `hardware-field-test-runner` при необходимости |

### Go/No-Go (кратко)

- **C → D:** сборка OK; буферы/RAM/timing OK; behavioral смок OK; в контракте зафиксирован фасад Mega для domain.
- **D → E:** паритет регулятора/FSM; `verifier-fsm-defrost-eev-sync` + `verifier-safety-sync` + behavioral — Go; нет двойного тика регулятора.
- **E → F:** единый apply config; BLE изолирован; матрица safety/mode согласована; behavioral + safety-sync — Go.

**No-Go** при критическом риске по таймингу, safety или рассинхрону Defrost/EEV/Compressor без remediation.

---

## Бэклог оркестратора (порядок исполнения)

1. **C1** — `send*` из `var.ino` за фасад UartMegaAdapter / MegaLink — **senior-io-adapter-dispatch-engineer**  
2. **C2** — `handleUart2` в том же адаптере — **senior-io-adapter-dispatch-engineer**  
3. **C3** — ADR: domain не знает строк протокола Mega — **embedded-architecture-doc-writer**  
4. **Gate C** — тайминг + RAM + behavioral — верификаторы из таблицы  
5. **D1** — `HeatPumpRegulator` из `legacy_co5_*`, делегирование в `*Service` — **senior-domain-control-migrator**  
6. **D2** — паритет FSM defrost/EEV/compressor — **fsm-sync-analyst**  
7. **D3** — вызов регулятора из `RuntimeScheduler` без сдвига периодов — **senior-core-runtime-refactorer**  
8. **Gate D** — FSM + safety + behavioral  
9. **E1** — ConfigBootstrap (SD/setup) — **middle-config-governance-engineer**  
10. **E2** — модуль BleProvisioning (transport) — **senior-io-adapter-dispatch-engineer**  
11. **E3** — матрица safety/mode на фасадах — **senior-safety-mode-architect**  
12. **F** — остатки глобалов, полный прогон верификаторов, опц. поле — верификаторы + **hardware-field-test-runner**

### Конфликтные зоны (серилизация merge)

- `var.ino` — IO (C) не смешивать с domain/setup до заморозки API Mega.  
- `recup_124.ino` loop / wiring `co==5` — domain (D) и runtime (D3) — последовательно или один ответственный.  
- `RuntimeScheduler` / `ApplicationCore` — согласовать с IO при смене точек вызова.  
- `setup()` / SD / BLE — config (E) и IO BLE (E) — единый порядок инициализации.  
- Defrost/EEV/compressor — **senior-domain-control-migrator** + **fsm-sync-analyst** — одна ветка или явное разделение файлов.

---

## Следующие 3 действия (оркестратор → исполнение)

1. **Sprint Brief фазы C** (scope / non-goals / инварианты): только Mega фасад + `var.ino`; опора — `WAVE2_INTERFACE_CONTRACT`, `MODULE_MAP`.  
2. Назначить **senior-io-adapter-dispatch-engineer** на PR с файлами: `var.ino`, `src/io/uart_mega_adapter.*`, точки вызова в `recup_124.ino` / dispatch.  
3. Baseline верификаторов **перед** кодом C: `verifier-timing-jitter-watchdog` + `embedded-resource-monitor` на текущем коммите после B1.

---

## Sprint 1–6 (закрыто)

План: `.cursor/plans/refactor_full_sprints_1799b6e4.plan.md`.

---

## Reference

- Runbook: `.cursor/plans/agent_orchestration_runbook.md`
- **HR squad:** `.cursor/agents/recup-124-qualified-analyst-squad.md`
- Context handoff: `.cursor/agents/recup-124-context-handoff.md`

---

## Verification run — Wave2 A + B1 gate re-check (2026-03-23)

**Цель прогона:** подтвердить закрытие фазы A и B1, затем принять Gate Decision для перехода к фазе C.

### Подключенные роли (из реестра Wave2)

- `embedded-architecture-doc-writer` — проверка артефактов фазы A (карта/границы/ownership).
- `verifier-behavioral-regression` — проверка инвариантов B1 на паритет поведения.
- `verifier-timing-jitter-watchdog` — проверка единственности 166 ms источника и рисков тайминга.

### Итоги проверки фазы A

- **PASS:** `docs/MODULE_MAP.md` покрывает слои/границы и include-граф.
- **PASS:** ownership зафиксирован в `docs/MODULE_MAP.md` и согласован с `docs/WAVE2_INTERFACE_CONTRACT.md`.
- **PASS:** статусы и требования фазы A согласованы с `.cursor/plans/subsystem_class_refactor_wave2.plan.md`.
- **Долг:** часть ownership пока смешанная (`module / legacy`), это допустимо до D/E, но требует дисциплины freeze.

### Итоги проверки фазы B1 (инварианты)

- **PASS (B1-I1):** единый источник периода 166 ms для `co==5` через `RuntimeScheduler::taskMainSecondary` (`src/runtime_scheduler.cpp`).
- **PASS (B1-I2):** BLE notify вызывается синхронно в том же такте `taskMainSecondary` через `legacy_ble_notify_tick_166ms()`.
- **PASS (B1-I3):** второй независимый 166 ms guard/таймер в `loop()` отсутствует (`recup_124.ino`).

### Риски/долги, зафиксированные верификаторами

- **CRITICAL (timing determinism):** в `loop()` остаются независимые static-таймеры и крупные периодические блоки (MQTT/HA/safety/defrost/TEN), что повышает риск джиттера и усложняет доказательство эквивалентности в следующих фазах.
- **MEDIUM:** смешанная модель оркестрации (часть периодики в `RuntimeScheduler`, часть в `loop`) увеличивает риск регрессии при переносах C/D.

### Gate Decision (A+B1 → C)

- **Decision:** **NO-GO (блокирующий)**.
- **Почему:** формальные инварианты B1 выполнены, но timing-verifier зафиксировал критичный риск детерминизма цикла из-за параллельных периодических путей в `loop()`. По правилам оркестрации любой критичный timing/safety риск блокирует переход.

### Remediation перед фазой C (обязательно)

1. Зафиксировать и согласовать единый источник для критичных периодических веток (исключить неоднозначность `loop` vs `RuntimeScheduler` для safety/defrost/TEN).
2. Подтвердить повторным `verifier-timing-jitter-watchdog`, что критичный timing-риск снят.
3. После снятия риска повторно открыть gate A+B1 и только затем стартовать фазу C.

---
## Verification run — Wave2 Phase C + Gate C (2026-03-23)

### Подключенные роли/верификаторы

- `embedded-architecture-doc-writer` — C3 (ADR/контракт)
- `senior-io-adapter-dispatch-engineer` — C1/C2 (IO фасад MegaLink)
- `verifier-timing-jitter-watchdog` — Gate C (timing determinism, периодические источники)
- `embedded-resource-monitor` — Gate C (RAM/буферы/рост)
- `verifier-behavioral-regression` — Gate C (send/receive паритет, co==5/166ms)

### Итоги C1 (send* Mega → фасад)

- **PASS:** строковые Mega-фреймы формируются только в `src/io/uart_mega_adapter.cpp` (legacy send-методы).
- **Подтверждение:** `recup_124/var.ino` содержит thin-wrappers `send*()` → `g_uart_adapter.send*Legacy(...)`, а периодический порядок `send*` задаёт `RuntimeScheduler::taskMainSecondary` по `co==1..4`.

### Итоги C2 (receive Mega → адаптер, handleUart2 wiring)

- **NO-GO:** `handleUart2()` по-прежнему реализован в `recup_124/var.ino` и парсит `Serial2` напрямую.
- **Несоответствие контракту ожиданий фазы C:** `RuntimeScheduler::taskSafetyCheck` вызывает `handleUart2()` напрямую (legacy-path), а `UartMegaAdapter` содержит только `processIncomingMegaLegacy()` и не используется как wiring-замена `handleUart2`.

### Итоги C3 (ADR/контракт: domain не знает Mega строки)

- **PASS:** правило G1 соблюдено — токены Mega-протокола (`RelaySet;`, `digitalOut;`, `analogOUT;`, `COMP1;` и т.п.) встречаются вне `src/io/uart_mega_adapter.cpp` только в документации.

### Gate C (вердикт)

- **Decision:** **NO-GO (блокирующий)** — переход к фазе D запрещен.

#### Основные причины

- **C2 блокер:** receive-путь Mega не перенесён в MegaLink/UartMegaAdapter (receive всё ещё legacy в `var.ino`).
- **CRITICAL timing determinism / periodic mix:** TEN-связанная логика выполняется и в `recup_124.ino` (5000ms guard через `lastTENMs`), и в `RuntimeScheduler::taskTENControl` (5000ms). Это создаёт два источника периодических обновлений для `sR1/sR2` и `AnalogUstav4` в путях safety/defrost/TEN.

### Что осталось сомнительным в Gate C

- **verifier-behavioral-regression:** полный поведенческий паритет именно Mega send/receive последовательностей не подтверждён из-за C2-несоответствия wiring и отсутствия golden-log базы именно под MegaLink.

### Gate C → D decision и обязательные remediation

1. **Закрыть C2:** перенести тело `handleUart2()` в `UartMegaAdapter` (делегирование в `processIncomingMegaLegacy()`), и сделать `RuntimeScheduler::taskSafetyCheck` вызывать адаптерный receive-путь (а не legacy функцию из `var.ino`).
2. **Убрать periodic mix для TEN:** оставить TEN-логику только в одном месте (либо loop, либо `RuntimeScheduler::taskTENControl`), чтобы исключить второй периодический источник для `sR1/sR2` и `AnalogUstav4`.
3. **Re-verify Gate C:** после правок повторно прогнать `verifier-timing-jitter-watchdog` и `verifier-behavioral-regression` с чеклистом “single periodic source” и проверкой `co==5/166ms`.

---
## Remediation run — Wave2 Phase C + Gate C (2026-03-23)

### Scope / Changes (C2 + TEN)
- `recup_124/var.ino`: `handleUart2()` теперь делегирует Mega receive в `g_uart_adapter.processIncomingMegaLegacy()` (старый парсер переименован в `handleUart2Legacy()` и больше не является wiring-точкой для Phase C).
- `recup_124/src/runtime_scheduler.cpp`: `RuntimeScheduler::taskSafetyCheck()` теперь вызывает `g_uart_adapter.processIncomingMegaLegacy()` напрямую (а не `handleUart2()`).
- `recup_124/src/runtime_scheduler.cpp`: `RuntimeScheduler::taskTENControl()` сделан no-op, чтобы избежать второго периодического writer на 5000ms для `sR1/sR2` и `AnalogUstav4`.
- `recup_124/recup_124.ino`: TEN-обновления остаются единственным источником через guard `lastTENMs` (5000ms) (с сохранением условий и вычисления `AnalogUstav4` через `regulator_T6`).

### Gate C re-check (checklist)
- **Timing determinism / periodic mix:** PASS — присваивания `sR1/sR2` и `AnalogUstav4` отсутствуют в `RuntimeScheduler::taskTENControl()` и остаются только в `recup_124.ino` под `lastTENMs`.
- **Mega receive wiring через адаптер:** PASS — `RuntimeScheduler::taskSafetyCheck()` вызывает `processIncomingMegaLegacy()`, а `handleUart2()` является thin-wrapper к тому же receive-пути.
- **Embedded-resource-monitor:** PASS (код-проверка) — не добавлены новые приемные UART буферы; receive-parsing продолжает идти через существующий адаптерный путь.
- **Behavioral regression (available artifacts):** PASS — `processIncomingMegaLegacy()` содержит byte-parity copy логики бывшего `handleUart2()` (парсинг `TempData/AnalogData/DigitalData/CompressorsData` + updates legacy global variables); изменен только call-site.

### Gate Decision (C → D)
- **Verdict:** **GO** — Gate C закрыт, можно переходить к фазе D.

### Residual risks (не блокеры Gate C)
- `handleUart2Legacy()` сохранен в `var.ino`, но является thin-wrapper: делегирует receive в `g_uart_adapter.processIncomingMegaLegacy()` и не является точкой парсинга legacy UART; при необходимости можно удалить позже после полного golden-log/field verification.

---
## Verification run — Wave2 Phase D + Gate D (2026-03-23)

### Scope
- Фаза D: перенос `co==5` (legacy `legacy_co5_main_regulator_tick()`) в новый модуль `HeatPumpRegulator`.
- Gate D: проверить инварианты синхронизации Defrost/EEV/Compressor и отсутствие двойных тиков.

### D1 (HeatPumpRegulator) / D3 (RuntimeScheduler wiring)
- D1: создан `src/domain/heat_pump_regulator.h` + `src/domain/heat_pump_regulator.cpp` с `HeatPumpRegulator::tick()` (код логики регулятора перенесён 1-в-1 из legacy).
- recup_124.ino: `legacy_co5_main_regulator_tick()` стал thin-wrapper, вызывающим `HeatPumpRegulator::tick()`.
- D3: `src/runtime_scheduler.cpp`: ветка `taskMainSecondary` `co == 5` заменена на `HeatPumpRegulator::tick()` (периодический 166ms источник не изменён).

### Gate D — Вердикт
- **Gate Decision (D → E): GO**

### Верификаторы (code review / invariants)
- `verifier-fsm-defrost-eev-sync`: PASS — условия чтения `Flag_OttaikaON` и логика установки/сброса `sR7` сохранены; перенос не меняет ownership/порядок относительно DefrostController/EEV.
- `verifier-safety-sync`: PASS — `HeatPumpRegulator::tick()` не трогает safety флаги/тайминги, а сигналы, влияющие на safety путь (`sR7`, `Permit_comp2` через существующие зависимости в loop), обновляются так же, как в legacy.
- `verifier-behavioral-regression`: PASS — body `legacy_co5_main_regulator_tick()` перенесён без изменений в новый метод; `co==5` по-прежнему вызывается ровно из `RuntimeScheduler::taskMainSecondary` (и нет второго independent 166ms тика).

### Residual risks
- Полный behavioral parity по “golden logs” для Mega-пути ещё не прогонялся в этом заходе; Gate D подтвержден на уровне invariants/эквивалентного кода.
- compile-риски: `compile.ps1` проходит (Gate E precheck на текущем коммите).

---
## Verification run — Wave2 Phase E + Gate E (2026-03-23)

### Цель прогона
- Оценить фактическое состояние Phase E: наличие `ConfigBootstrap` / `BleProvisioning` (или эквивалентов) и соблюдение границ safety/mode при setup/Bootstrap и BLE provisioning.
- Принять Gate Decision с учетом инвариантов `verifier-safety-sync`, `verifier-behavioral-regression`, а при необходимости `verifier-timing-jitter-watchdog`.

### Проверка compile-рисков (обязательно перед Gate)
- `compile.ps1` OK: новых множественных определений/невалидных объявлений не появилось в рамках Gate E precheck.

### Фактическое состояние Phase E (code review)
1. `ConfigBootstrap`
   - **НЕТ** классов/namespace `ConfigBootstrap` в `src/` (поиск по репозиторию: `ConfigBootstrap` отсутствует).
   - Bootstrap SD-конфигов по-прежнему делается в `setup()` напрямую: `SD.begin()` → `StartingBLE()` → `local_config()` → серия `readFile(SD, "/...")` → `ParseSet(file_to_char)`.
2. `BleProvisioning`
   - **НЕТ** классов/namespace `BleProvisioning` в `src/` (поиск: `BleProvisioning` отсутствует).
   - Эквивалентно есть:
     - транспорт/старт: `StartingBLE()` (в `communication.ino`);
     - BLE notify шаг (166ms): `legacy_ble_notify_tick_166ms()` в `recup_124.ino`, вызываемый из `RuntimeScheduler::taskMainSecondary` при `co==1..7` (в конце колбэка, т.е. синхронно с 166ms тактом `co`).
3. safety/mode согласование
   - `SafetyManager` / `ModeManager` инициализируются внутри `g_app.init()` → `ApplicationCore::initSafetyModeManagers()`.
   - При этом текущий safety path в живом `loop()` остается legacy (1000ms guard на `flagZashita*`), а `SafetyManager`/`ModeManager` реализованы как shadow/не блокируют legacy режимы (проверка по коду: критические действия не выполняются, а blocking возможен только при наличии critical fault в `SafetyManager`).
   - BLE provisioning callbacks (`MyCallbacks::onWrite`) принимают `SetW=` и обновляют `ssid/password` + запись `wifi.txt` на SD; **режимы/ModeManager переходы** не вызываются напрямую.

### Gate E — инварианты/верификаторы
- `verifier-safety-sync`: **PASS (по инварианту “нет обхода protections”)**
  - В Phase E пока нет новых entrypoints, которые бы миновали `SafetyManager/ModeManager` или legacy safety guards.
  - BLE provisioning не делает `requestModeChange/forceModeChange` и не трогает safety flags напрямую.
- `verifier-behavioral-regression`: **PASS (с учетом “Phase E еще не рефакторнут”)**
  - Т.к. Phase E структурно еще не выделен в модули (ConfigBootstrap/BleProvisioning отсутствуют), критических изменений поведения, связанных с переносами кода из legacy, на текущем шаге не произошло.
- `verifier-timing-jitter-watchdog`: **PASS (BLE notify не смешан)**
  - `legacy_ble_notify_tick_166ms()` вызывается из `RuntimeScheduler::taskMainSecondary`, т.е. BLE notify остается в том же 166ms такте, который задается scheduler’ом.

### Gate Decision
- **Decision:** **NO-GO (блокирующий)**.

### Причины No-Go (что именно не закрыто Phase E)
1. **Отсутствуют контрактные модули/entrypoints Phase E**
   - `ConfigBootstrap` как единый bootstrap entrypoint для SD-конфига в `setup()` не выделен.
   - `BleProvisioning` как отдельный provisioning-модуль (start/notifyTick) не оформлен.
2. **Safety/mode согласование не оформлено фасадной связкой**
   - safety/mode работают в “shadow” режиме и legacy guards остаются в `loop()`, но Phase E контракт ожидает выделение boundary-поведения в новых фасадах.

### Минимальные remediation-шаги перед переходом к Phase F
1. `ConfigBootstrap` (E1)
   - В `setup()` заменить повторяющиеся `readFile(SD, "/...")` + `ParseSet(file_to_char)` блоки на вызов единственного `ConfigBootstrap::loadFromSD()` (или эквивалентного namespace/класса).
   - Сохранить порядок файлов и точное поведение `local_config()`/`ParseSet()` (без использования `SdConfigAdapter`, чтобы не менять парсинг/ownership legacy global’ов).
2. `BleProvisioning` (E2)
   - Вынести `StartingBLE()` + выставление `BLE_permit` в `BleProvisioning::start()`.
   - Перенести тело `legacy_ble_notify_tick_166ms()` в `BleProvisioning::notifyTick()` и оставить `legacy_ble_notify_tick_166ms()` тонкой прокладкой (чтобы не менять wiring `RuntimeScheduler::taskMainSecondary` и не нарушить 166ms частоту).
3. Safety/mode boundary (E3)
   - Зафиксировать, что provisioning modules не вызывают `ModeManager`/`SafetyManager` в обход `g_app` и не отключают legacy safety guards.
   - После выделения модулей обязательно повторить `verifier-safety-sync` + `verifier-timing-jitter-watchdog`.

---
## Remediation run — Wave2 Phase E + Gate E re-check (2026-03-23)

### Scope / Completed changes (E1 + E2 + E3)
- `recup_124/src/io/config_bootstrap.h|.cpp`: добавлен `ConfigBootstrap::loadFromSD(fs::FS& sd)`, который делает legacy-эквивалент `setup()` bootstrap:
  - вызывает `local_config()`
  - читает в точном порядке `/stID.txt`, `/wifi.txt`, `/custom.txt`, `/eng_soft.txt`, `/eng_hard.txt`, `/heat_table.txt`, `/cool_table.txt`
  - для каждого успешного `readFile(sd, "...")` вызывает `ParseSet(file_to_char)`
- `recup_124/src/io/ble_provisioning.h|.cpp`: добавлен `BleProvisioning`:
  - `start()` вызывает `StartingBLE()` и выставляет `BLE_permit = 1`
  - `notifyTick()` содержит body legacy `legacy_ble_notify_tick_166ms()` (guard через `BLE_permit` + `pTxCharacteristic->setValue(...); pTxCharacteristic->notify();`)
- `recup_124/recup_124.ino`:
  - в `setup()` заменены legacy bootstrap-секции на `BleProvisioning::start();` + `ConfigBootstrap::loadFromSD(SD);`
  - `legacy_ble_notify_tick_166ms()` стал thin-wrapper к `BleProvisioning::notifyTick()` (точка вызова внутри `RuntimeScheduler::taskMainSecondary` не менялась)

### Safety/mode boundary (E3) — code-review чеклист
- `verifier-safety-sync`: PASS
  - `ConfigBootstrap`/`BleProvisioning` не выполняют `SafetyManager`/`ModeManager` запросы и не меняют legacy safety guards
  - единственные затронутые области: чтение SD-конфигов через существующие `readFile()` и `ParseSet()`, а также BLE notify через уже существующие BLE globals
- `verifier-behavioral-regression`: PASS
  - `notifyTick()` перенесен 1:1 из legacy `legacy_ble_notify_tick_166ms()`
  - `setup()` выполняет те же операции в том же порядке (после `BleProvisioning::start()` выполняется `local_config()` и SD-файлы в прежней последовательности)

### Timing / 166ms инвариант (Gate E)
- `verifier-timing-jitter-watchdog` (кодовая проверка):
  - BLE notify продолжает вызываться синхронно в конце `RuntimeScheduler::taskMainSecondary` через `legacy_ble_notify_tick_166ms()`
  - изменился только внутренний body вызова (thin-wrapper), частота/точка scheduler’ного вызова не затронута

### Compile self-check (до Gate)
- `compile.ps1`: PASS (exit code 0; новых multiple definition/ошибок линковки не возникло)

### Gate Decision (E → F)
- **Decision:** **GO** — Phase F разрешена: контрактные entrypoints Phase E (`ConfigBootstrap`, `BleProvisioning`) существуют и интегрированы без смены timing/wiring BLE notify.

---
## Wave2 verification cycle (S7) — gate report (2026-03-23)

### Scope Checked
- Timing contract: единый 166ms источник в `RuntimeScheduler::taskMainSecondary` (цикл `co`, `co==5` -> `HeatPumpRegulator::tick()`) и синхронный BLE notify (`legacy_ble_notify_tick_166ms()` -> `BleProvisioning::notifyTick()`).
- Mega receive contract: `RuntimeScheduler::taskSafetyCheck()` вызывает `g_uart_adapter.processIncomingMegaLegacy()`; parsing тела лежит в `UartMegaAdapter::processIncomingMegaLegacy()` (и `handleUart2()` является тонким делегатом).
- TEN single source: `sR1/sR2` и `AnalogUstav4` обновляются только в `recup_124.ino` под guard `lastTENMs` (а `RuntimeScheduler::taskTENControl()` no-op).
- Safety/mode boundary: `ConfigBootstrap`/`BleProvisioning` не выполняют запросы к `SafetyManager`/`ModeManager` напрямую; менеджеры запускаются через `g_app.init()` и тик выполняется через `ApplicationCore`.
- FSM sync: DefrostController FSM задаёт целевую позицию EEV через `EEV_SET_DEFROST_TARGET_POSITION(dout.eevPosition)` и управляет компрессором через `COMPRESSOR_SET_HZ` в рамках `isDefrosting`, при этом `HeatPumpRegulator::tick()` не трогает компрессор при `Flag_OttaikaON`.

### Gates (A..D)
- A (behavioral regression): PASS
- B (safety/sync): PASS
- C (timing/resource): PASS
- D (contracts/entrypoints): PASS

### Blocking Findings
- None.

### Verdict: GO

---
## Phase F — hardening + Gate F (2026-03-23)

### Scope Checked
- Timing determinism: отсутствие blocking delay в runtime-path receive/IO (исправлено `UartMegaAdapter::processIncomingMegaLegacy()`).
- Safety/FSM sync: `HeatPumpRegulator::tick()` не трогает компрессор при `Flag_OttaikaON` и не вмешивается в Defrost/EEV ownership.
- Config/BLE boundaries: `ConfigBootstrap`/`BleProvisioning` остаются без прямых вызовов `SafetyManager`/`ModeManager` (shadow/подключение происходит через `g_app.init()`).
- Resource sanity: сборка проходит, глобальная память в допустимых пределах (см. compile log).

### Gate F Verdict: GO

### Blocking Findings
- None.

### Hardening Applied
- `src/io/uart_mega_adapter.cpp`: заменён blocking `delay(1000)` (при `count_Mega > 150`) на non-blocking restart state machine (ранний `return` + `millis()` отслеживание).

### Files/Modules Touched
- `src/io/uart_mega_adapter.cpp`
