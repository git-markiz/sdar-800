# Agent orchestration status

## Ad-hoc: Cool + Cust persist + table EEV (2026-05-20)

### Sprint Brief

- **Track B:** MQTT `set/power`, `set/mode`, `set/temperature` → `/custom.txt` (`persistCustToSD`).
- **Track A:** `modeHP==2 && ERV_mode==1` → `workERV_tableCool()` по `cool_table`, оси `X_ax_cool`/`Y_ax_cool`.
- PID Direction обновляется при MQTT `set/mode`.

### Gate C — compile

- **PASS (2026-05-20):** `compile.ps1`, FQBN `esp32:esp32:esp32:PartitionScheme=huge_app`.

### Gate Decision

- **Track B:** Go (поле: запись SD, смена режима подтверждены).
- **Track A:** remediation применён — `workERV()`: `modeHP==2 && !Flag_OttaikaON` → `workERV_tableCool` (без `ERV_mode`, без `forceState`). Повторная проверка на объекте.
- Отчёты: `docs/SPRINT_COOL_CR.md`, `docs/COOLING_MODE_ANALYSIS.md`.

### Ad-hoc: OTA через HA (2026-05-20)

- `ota_update.ino`: `UpdateSoftFromUrl`, `canStartOta`, MQTT `set/firmware_update`, `firmware/version`, `system/ota_*`
- SD: `ota_url`, `ota_enabled` в `mqtt_config.txt`; пример `docs/mqtt_config.example.txt`
- HA: кнопка + sensors в `ha/pvu_devices.yaml`; runbook `docs/OTA_RELEASE_RUNBOOK.md`
- **compile:** PASS; версия `rEcup_124.4(ota-ha)`
- **Gate поле:** pending — один цикл OTA с HA `/local/` на стенде (чеклист в runbook)

### Ad-hoc: Ручной EEV MQTT (2026-05-20)

- `manual_eev_control` / `manual_eev_target` (0–250); `workERV_manual()` приоритет над cool/PID; не при `Flag_OttaikaON`.
- MQTT: `set/eev_control`, `set/eev_position`; телеметрия `eev/mode`, `eev/target`.
- **compile:** PASS; док: `docs/HA_EEV_MANUAL.md`.

---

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
