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

- В среде агента `arduino-cli` отсутствует; локально: `cd recup_124` и `arduino-cli compile -b esp32:esp32:esp32 .` или проектный `compile.ps1`, если есть.

## Verification (кратко, ручной чеклист)

1. Регрессия: power ON, compressor ON — как раньше.
2. Вент ON, compressor OFF — Hz к стопу, sR7=0, автооттайка не стартует.
3. Оттайка активна → compressor OFF — оттайка срывается, флаги согласованы.
4. Ручная оттайка MQTT не стартует при compressor OFF.
5. Нет лишних `delay` в `loop` (изменения только в существующих ветках).

## Gate Decision

**Условный Go** при успешной локальной сборке и прохождении чеклиста на стенде. Риск: мягкая авария выставляет HZ1, но перед отправкой на инвертор `co==4` принудительно обнуляет при OFF по MQTT (компрессор не крутится; откат по давлению может вести себя иначе — приемлемо для режима «только вент»).
