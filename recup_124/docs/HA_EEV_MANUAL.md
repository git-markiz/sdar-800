# Ручной EEV через MQTT / Home Assistant

Префикс топиков: `mqttConfig.base_topic` (пример: `sundue/sdar-800/`).

## Команды

| Топик | Payload | Действие |
|-------|---------|----------|
| `set/eev_control` | `MANUAL` | Ручной режим, таблица/PID не управляют EEV |
| `set/eev_control` | `AUTO` | Автоматика (cool — таблица, heat — `eev_controller`) |
| `set/eev_position` | `0`…`250` | Целевая позиция (шаги ESP/MEGA) |

При оттайке (`Flag_OttaikaON`) ручной режим **не** перехватывает EEV — управляет FSM оттайки.

## Телеметрия (~10 s + сразу после команд)

| Топик | Значение |
|-------|----------|
| `eev/position` | `currentERV` (фактическая учётная позиция) |
| `eev/mode` | `MANUAL` / `AUTO` |
| `eev/target` | цель в MANUAL; в AUTO — текущая `currentERV` |

## Home Assistant (MQTT)

**Switch** — ручной режим:

```yaml
switch:
  - name: "SDAR EEV Manual"
    state_topic: "sundue/sdar-800/eev/mode"
    command_topic: "sundue/sdar-800/set/eev_control"
    payload_on: "MANUAL"
    payload_off: "AUTO"
    state_on: "MANUAL"
    state_off: "AUTO"
```

**Number** — целевая позиция:

```yaml
number:
  - name: "SDAR EEV Position"
    state_topic: "sundue/sdar-800/eev/target"
    command_topic: "sundue/sdar-800/set/eev_position"
    min: 0
    max: 250
    step: 1
    mode: box
```

В Lovelace: conditional card — number виден только при `switch` = MANUAL.

## Полевая проверка

1. AUTO, cool/heat — как раньше (`EEV cool_table` или `EEV Контроллер`).
2. MANUAL, position=200 — Serial `EEV manual`, `currentERV` → 200.
3. position=80 — следующий тик `workERV`: один `sendERV` с полным dERV.
4. AUTO — снова автоматика.
5. Оттайка в heat — ручной не мешает FSM.
