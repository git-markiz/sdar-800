# S3 Runtime Trace — Инструкция

## Цель

Собрать минимальные runtime-доказательства для Gates B и C (safety/sync, timing) при верификации Sprint 3.

## Минимальный trace (всегда включён)

- **init:** после `g_app.init()` в Serial выводится `[g_app] init OK`
- **tick:** каждые 60 секунд выводится `[g_app] tick <millis>`

### Как собрать

1. Собрать: `.\compile.ps1` в `recup_124/`
2. Прошить ESP32
3. Открыть Serial Monitor (115200 baud)
4. Включить питание / reset
5. Убедиться: строка `[g_app] init OK` после старта
6. Подождать 1–2 минуты — строки `[g_app] tick 60000`, `[g_app] tick 120000` и т.д.
7. Сохранить лог в файл

## Полный S3 compare trace (опционально)

Для сравнения поведения SafetyManager и ModeManager с legacy-путём:

1. В `src/safety_mode_feature_flags.h` установить:
   ```c
   #define FF_S3_SAFETY_MANAGER 1
   #define FF_S3_MODE_MANAGER 1
   #define FF_S3_TRACE_COMPARE 1
   ```
2. Пересобрать и прошить
3. В логе появятся дополнительные строки:
   - `SafetyManager initialized (Sprint 3)`
   - `ModeManager initialized (Sprint 3)`
   - Раз в 5–10 с: `logModeState` / `logSafetyState`

## Передача результатов

- Приложить сохранённый лог к отчёту верификации
- sprint-verification-proxy использует его для Gates B и C
