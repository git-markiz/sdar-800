# Поручение исполнителю: `senior-domain-control-migrator` (S4, продолжение)

Скопируй в чат с агентом **senior-domain-control-migrator** (сильная модель — см. `.cursor/agents/MODEL_GUIDE.md` в IDE).

---

## Контекст

- Правила: `refactoring-orchestration` в `.cursor/rules/` (Lead выдал задачу).
- Код: `src/domain/`, `defrost_legacy_shim.h`, `domain_feature_flags.h`.
- **`FF_S4_DEFROST_SERVICE=0`** (дефолт) — как раньше; при **`1`** — вызовы через `g_defrost_service`.

## Сделано (фаза 2a)

- `defrost_legacy_shim.h` + `DEFROST_*` в `recup_124.ino`, `var.ino`, `ha_integration.ino`.

## Следующие шаги исполнителя

1. `.\compile.ps1`
2. Migration Diff (таблица файл → макрос/флаг → риск)
3. План: EEV / компрессор под `FF_S4_EEV_SERVICE`, `FF_S4_COMPRESSOR_SERVICE`
4. Артефакты для верификаторов S4 (runbook §5)

## Запреты

- Serial2/MQTT из доменных модулей; снятие флагов без регрессии на железе.
