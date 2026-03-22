# Sprint 4 Brief — Domain control migration

> Копия для git; master в IDE: `.cursor/plans/SPRINT_4_BRIEF.md`

## Цель

Вынести критичную control-логику в доменные сервисы с явными контрактами, не ломая legacy-путь в `recup_124.ino`.

## Фаза 1

- Каталог `src/domain/`: флаги `domain_feature_flags.h` (по умолчанию всё **выкл.**).
- Фасады: `DefrostService`, `EevService`, `AirflowService`, `HumidityService`; `CompressorService` — чистые функции в заголовке.
- Контракты: `contracts/domain_service_contracts.h`.
- `domain_registry_init()` — из `ApplicationCore` при **`FF_S4_DOMAIN_LAYER 1`**.

## Фаза 2a — shim оттайки (исполнитель S4)

- `src/domain/defrost_legacy_shim.h`: макросы `DEFROST_GET_STATE` / `START` / `STOP` / `UPDATE`.
- При **`FF_S4_DEFROST_SERVICE 0`** (дефолт) — прямые вызовы `defrost_controller` (поведение как раньше).
- При **`FF_S4_DEFROST_SERVICE 1`** — те же вызовы через `g_defrost_service` (тот же экземпляр FSM).
- Подключено в `recup_124.ino`, `var.ino` (`Ottaika_*`, `STOP_OnFault`), `ha_integration.ino` (MQTT defrost).

## Следующие фазы

1. EEV через `g_eev_service` под `FF_S4_EEV_SERVICE`; HZ1 через `CompressorService` под `FF_S4_COMPRESSOR_SERVICE`.
2. DTO/bridge вместо прямых глобалов в домене.
3. Верификаторы runbook §5 (S4) + железо `HARDWARE_FIELD_RUNBOOK.md` (в `.cursor/docs/`).
4. Поручение исполнителю: `docs/S4_EXECUTOR_HANDOFF.md`.

## Критерии приёмки S4 (итоговые)

- Сценарии defrost / EEV / компрессор эквивалентны baseline.
- Доменные модули не вызывают `Serial2`/MQTT напрямую.
- Gate A–D по runbook.

## Артефакты

| Артефакт | Статус |
|----------|--------|
| Sprint Brief | этот файл + `.cursor/plans/` |
| Interface contract | `src/domain/contracts/domain_service_contracts.h` |
| Migration plan | раздел «Следующие фазы» выше |
| Verification | после переноса логики — логи + compile |
| Gate Decision | по завершении S4 |
