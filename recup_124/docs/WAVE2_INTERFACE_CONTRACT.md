# Wave 2 — Interface Contract (фазы A–F)

**План:** `.cursor/plans/subsystem_class_refactor_wave2.plan.md`  
**Дата:** 2026-03-22  
**Статус:** фаза A зафиксирована; фаза B — единый источник 166 ms для `co==5` + BLE.

---

## 1. Замороженные границы (до завершения C/D)

| Правило | Смысл |
|---------|--------|
| **G1** | Доменный слой не формирует строк протокола Mega (`RelaySet;`, `digitalOut;`, …) — только через IO-фасад / `var.ino` до появления `MegaLink`. |
| **G2** | `DEFROST_*`, `EEV_*`, `COMPRESSOR_*` остаются точками расширения; новый код не обходит shims без ADR. |
| **G3** | `SafetyManager` / `ModeManager` при FF=0 не отключают legacy-пути; новые entry points не минуют защиты без `senior-safety-mode-architect`. |
| **G4** | Период **166 ms** для цикла `co` (1–7) и регулятора **`co == 5`** задаётся только **`g_scheduler` → `RuntimeScheduler::taskMainSecondary`**; второй независимый таймер 166 ms в `loop` запрещён (устранено в Wave2-B1). |
| **G5** | BLE notify (ssid/password) вызывается с той же частотой, что и шаг `taskMainSecondary` (166 ms), синхронно с инкрементом `co`. |

---

## 2. Владение состоянием (черновик → `SystemState`)

| Группа | Сейчас | Целевой владелец (фаза D+) |
|--------|--------|----------------------------|
| Флаги защит / откат | глобалы в `recup_124.ino` | `SystemState.safety` + legacy до слияния |
| HZ1, counter_Comp1, sR7, Permit_comp2 | глобалы | `HeatPumpRegulator` + зеркало в `SystemState` |
| `co` (1–7) | глобал | остаётся в legacy до `MegaLink`; не дублировать вторым счётчиком |
| Датчики st*, sR*, dig* | глобалы | `PlantSnapshot` / расширение `SystemState` |

---

## 3. Точки вызова orchestration

```
setup():  g_app.init(); g_runtime_scheduler.init();
loop():   g_app.tick(now_ms); g_runtime_scheduler.tick(now_ms);
          // далее: MQTT, safety 1s, TEN 5s, defrost 1s, SET_ON main block — без второго 166ms guard
```

---

## 4. Верификация после B1

- Сборка `compile.ps1` OK.
- Сценарий: при `co==5` регулятор отрабатывает в том же такте, что и раньше относительно смены `co` (синхронизация с Mega-циклом).
- BLE: notify не реже/не чаще, чем один раз на период `taskMainSecondary`.

---

## 5. Следующие шаги (оркестратор)

- **C:** `MegaLink` / расширение `UartMegaAdapter` — перенос `send*`, `handleUart2`.
- **D:** `HeatPumpRegulator::tick()` — тело из `legacy_co5_main_regulator_tick()`.
- **E:** `ConfigBootstrap`, `BleProvisioning` (класс), согласование safety/mode.
