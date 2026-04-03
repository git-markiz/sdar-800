# Agent orchestration status — ad-hoc: MQTT компрессор отдельно от вентиляции

## Sprint Brief (зафиксировано)

- Отдельный MQTT-флаг разрешения компрессора ТН (`compressorMqttPermit`, по умолчанию `true`).
- Топики: subscribe `{base}set/compressor` ON/OFF; publish `{base}compressor/enabled` ON/OFF (разрешение, не обороты).
- `SET_ON` / вентиляция без изменения семантики; при OFF компрессора — не стартовать автооттайку; при активной оттайке — `Ottaika_STOP()`.
- UART/сервер (`communication.ino`) флаг не задаёт.

## Interface Contract

| Элемент | Значение |
|--------|-----------|
| Команда | `{base_topic}set/compressor` → `ON` / `OFF` |
| Состояние | `{base_topic}compressor/enabled` → `ON` / `OFF` |
| Локальный символ | `bool compressorMqttPermit` в `recup_124.ino`, `extern` в `ha_config.h` |

## Gate C — compile

- **PASS (2026-04-03):** из `recup_124/` выполнен `.\compile.ps1` (Arduino CLI, Windows).
- **FQBN:** `esp32:esp32:esp32:PartitionScheme=huge_app` — без `huge_app` сборка падает по размеру прошивки (~1.87 MB > default app partition).
- Эквивалент CLI: `arduino-cli compile -b esp32:esp32:esp32:PartitionScheme=huge_app .`
- В песочнице агента CLI может быть недоступен; локально или с allowlist — см. runbook.

## Verification (кратко, ручной чеклист)

1. Регрессия: power ON, compressor ON — как раньше.
2. Вент ON, compressor OFF — Hz к стопу, sR7=0, автооттайка не стартует.
3. Оттайка активна → compressor OFF — оттайка срывается, флаги согласованы.
4. Ручная оттайка MQTT не стартует при compressor OFF.
5. Нет лишних `delay` в `loop` (изменения только в существующих ветках).

## Gate Decision

**Go по коду и сборке (2026-04-03).** Gate C закрыт; чеклист верификации на стенде (пп. 1–5 выше) — рекомендуется перед выкладкой на объект, не блокирует фиксацию спринта в репозитории.

**Риск (как в брифе):** мягкая авария может выставлять HZ1, но перед отправкой на инвертор ветка `co==4` принудительно обнуляет при OFF по MQTT (компрессор не крутится; откат по давлению может вести себя иначе — приемлемо для режима «только вент»).
