# OTA прошивки ESP32 (Home Assistant)

## Чеклист перед OTA

- [ ] `.\compile.ps1` — SUCCESS, FQBN `PartitionScheme=huge_app`
- [ ] Версия в `recup_124.ino` (`version`) обновлена
- [ ] `.bin` скопирован в HA: `config/www/recup_124.ino.bin`
- [ ] URL открывается с ПК: `http://<IP_HA>:8123/local/recup_124.ino.bin`
- [ ] На SD в `/mqtt_config.txt`: `ota_url=...`, `ota_enabled=1`
- [ ] На объекте: **SET_ON=OFF**, компрессор 0 Hz, не оттайка, Wi‑Fi, SD вставлена
- [ ] BOOT **не нажимать** (только аварийный USB)

## mqtt_config.txt (пример)

```ini
mqtt_server=192.168.1.65
mqtt_port=1883
mqtt_user=mqtt_sdar-800
mqtt_password=***
base_topic=sundue/sdar-800/
mqtt_enabled=1
ota_url=http://192.168.1.65:8123/local/recup_124.ino.bin
ota_enabled=1
```

Используйте **IP** Home Assistant, не `homeassistant.local`.

## Запуск из Home Assistant

1. Кнопка **«Обновить прошивку ESP»** → MQTT `set/firmware_update` = `START`
2. Смотреть топики:
   - `system/ota_state`: idle → downloading → flashing → rebooting
   - `system/ota_progress`: 0–100
   - `system/ota_error` — при отказе/ошибке
3. После reboot: `firmware/version` = новая строка `version`

Альтернатива: payload = полный URL `http://...` в `set/firmware_update`.

## Отказ (rejected)

| ota_error | Причина |
|-----------|---------|
| ota_disabled | `ota_enabled=0` на SD |
| set_on_active | SET_ON=1 |
| compressor_running | currentHz1 > 0 |
| defrost_active | оттайка |
| no_wifi | нет Wi‑Fi |
| sd_not_ready | SD не смонтирована |

## Полевая проверка после OTA

| # | Проверка |
|---|----------|
| 1 | ESP boot, Serial «sd worked» |
| 2 | `firmware/version` в MQTT |
| 3 | `/custom.txt` на SD без изменений |
| 4 | cool: `EEV cool_table`; heat: `EEV Контроллер` |
| 5 | HA: power/mode/temperature, баланс, ручной EEV |

## Запасной путь (USB)

```powershell
cd recup_124
.\compile.ps1
arduino-cli upload -b esp32:esp32:esp32:PartitionScheme=huge_app -p COMx .
```

При необходимости BOOT+EN на плате ESP32.

## Риски

- Прошивка ~1.9 MB, partition `huge_app` — **нет rollback** на предыдущий слот
- Сбой питания при flash — восстановление USB
- `.bin` только с `huge_app`, иначе `update_end_failed`
- MEGA не обновляется этим OTA
