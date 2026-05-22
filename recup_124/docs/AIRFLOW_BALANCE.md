# Баланс притока и вытяжки (MQTT)

## Как считается

Базовая скорость: `airflow_target_percent` (или расчёт по влажности в `HUMIDITY_AUTO`).

Ручной баланс (`set/airflow_diff`, −30…+30) — **разница скоростей** `fan_pr - fan_v`:

- при `diff = 10`: приток `base + 5`, вытяжка `base - 5` → в MQTT и слайдере **10**, не 20
- положительный `diff` — приток быстрее вытяжки

## Почему «не менялось» (исправлено 2026-05-20)

1. **`airflow_auto_balance` был `true` по умолчанию** — при авто ветке использовался `calculateAutoBalance()`, который всегда возвращает **0** (заглушка без датчиков). Команда `set/airflow_diff` сохранялась, но на `fan_pr`/`fan_v` не влияла.
2. **HA** показывал `airflow/speed_difference` (факт `fan_pr - fan_v`), а не заданный баланс — слайдер «отскакивал» к 0.

Сейчас: авто по умолчанию **выкл**; при `set/airflow_diff` авто принудительно выключается; состояние слайдера — `airflow/balance_diff`.

## Топики

| Команда | Топик | Телеметрия |
|---------|--------|------------|
| Общий % | `set/airflow_percent` | `airflow/target_percent` |
| Баланс | `set/airflow_diff` | `airflow/balance_diff` (задание), `airflow/speed_difference` (факт) |
| Авто (заглушка) | `set/airflow_auto_balance` ON/OFF | `airflow/auto_balance` |

Скорости на MEGA: `analogOUT` из `fan_pr`/`fan_v` при включённых реле вентиляторов `sR5`/`sR6`.

## Проверка

1. Прошить ESP32, перезагрузить HA (если меняли `pvu_devices.yaml`).
2. «ПВУ Воздухообмен» 45%, «Балансировка» +10 → `balance_diff` и `speed_difference` = **10**, `fan_pr`/`fan_v` ≈ 50/40 (с учётом min 20%).
3. Serial: при смене баланса — отличие `Fan IN` / `Fan OUT` после `updateAirflow`.
