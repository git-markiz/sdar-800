# Режим охлаждения и конфигурация SD

## Кратко

- `modeHP = 2` — охлаждение; PID притока: `regulator.setDirection(REVERSE)`.
- После reboot настройки пользователя берутся из **`/custom.txt`** (`Cust;SET_ON;T_goal;modeHP;rekupMode`).
- **MQTT** (с этой прошивки) снова пишет `custom.txt` при `set/power`, `set/mode`, `set/temperature`.
- **EEV в cool:** таблица `cool_table` (`workERV_tableCool`). **Поле 2026-05-20:** при `ERV_mode==2` на SD срабатывал `eev_controller` — нужна правка условия (см. ниже).

## Формат Cust

```
Cust;<SET_ON 0|1>;<T_goal>;<modeHP 1|2>;<rekupMode>
```

Пример эталона SD: `Cust;0;26;1;1` — heat, standby, T_goal=26.

## Цепочка boot

1. `local_config()`
2. SD: `stID`, `wifi`, `custom`, `eng_soft`, `eng_hard`, `heat_table`, `cool_table`
3. `modeHP_ONstart = modeHP`, PID limits/direction

## Таблица cool EEV

| Ось | Датчик | Массив |
|-----|--------|--------|
| X | st6 приток | `X_ax_cool[]` |
| Y | st4 фреон | `Y_ax_cool[]` |
| Индекс | `X_column + Y_row * 8 + 1` | `cool_table[]` |

**Условие:** `modeHP==2 && !Flag_OttaikaON` — в cool всегда таблица; `eev_controller.update()` не вызывается. В heat — `eev_controller`. `ERV_mode` на таблицу в cool не влияет.

**Диагностика на объекте:** в Serial Monitor при старте — `ERV_mode = …`; в cool — искать `EEV cool_table`, не `EEV Контроллер`.

## Полевая матрица

| ID | Шаг | PASS |
|----|-----|------|
| INT-1 | Boot с SD из `sdcard_files/` | |
| INT-2 | HA: cool, T_goal, power ON → `custom.txt` обновлён | |
| INT-3 | Power cycle → mode/temp/power сохранены | |
| INT-4 | Пуск в cool, sR4=1, компрессор по st6 | |
| INT-5 | 10 мин: EEV по таблице, Serial `EEV cool_table` | |
| INT-6 | heat → PID EEV, оттайка доступна | |
| INT-7 | Авария → проверить sR4 в cool (known risk) | |

## Известные риски (не закрыты в спринте)

1. Смена mode при работающем компрессоре → restart ESP при Hz&lt;3 (блок 937–946).
2. `STOP_OnFault`: sR4 может остаться 1 в cool.
3. `eev_controller` не различает cool — замена таблицей временная.

## Ручной EEV (HA)

- Switch `set/eev_control` → `MANUAL` / `AUTO`; number `set/eev_position` → **0–250**.
- В MANUAL (и не оттайка): `workERV_manual()` — один `sendERV(setERV - currentERV)` за тик 1 s.
- Документация HA: [`HA_EEV_MANUAL.md`](HA_EEV_MANUAL.md).

## HTTP legacy

`Send_data_to_server` по-прежнему принимает `Set=Cust;...` и пишет SD — совместимо с `persistCustToSD` (тот же формат).
