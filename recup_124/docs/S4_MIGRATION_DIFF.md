# Migration Diff: Domain Control Services (S4)

## Текущее состояние (все FF_S4_* = 0)

### 1. Defrost Service Migration (FF_S4_DEFROST_SERVICE = 0)

| Файл | Макрос/Флаг | Текущее поведение | Риск |
|------|-------------|-------------------|------|
| `defrost_legacy_shim.h` | `DEFROST_GET_STATE()` | `defrost_controller.getCurrentState()` | ✅ Безопасно |
| `defrost_legacy_shim.h` | `DEFROST_START()` | `defrost_controller.start()` | ✅ Безопасно |
| `defrost_legacy_shim.h` | `DEFROST_STOP()` | `defrost_controller.stop()` | ✅ Безопасно |
| `defrost_legacy_shim.h` | `DEFROST_UPDATE()` | `defrost_controller.update()` | ✅ Безопасно |
| `recup_124.ino:949` | Условие старта | Прямой вызов через макрос | 🟡 Логика неизменна |
| `recup_124.ino:970` | Основной update | Прямой вызов через макрос | 🟡 Логика неизменна |
| `var.ino:649,653` | Ручное управление | Прямой вызов через макрос | 🟡 Логика неизменна |
| `ha_integration.ino:107,224` | MQTT публикация | Прямой вызов через макрос | 🟡 Логика неизменна |

**Статус**: ✅ ГОТОВ К МИГРАЦИИ. Все вызовы идут через shim-макросы.

### 2. EEV Service Migration (FF_S4_EEV_SERVICE = 0)

| Файл | Прямой вызов | Текущее поведение | Риск |
|------|--------------|-------------------|------|
| `recup_124.ino:438` | `eev_controller.initialize()` | Прямая инициализация | 🔴 **КРИТИЧНО** |
| `recup_124.ino:450` | `eev_controller.resetAdaptiveSettings()` | Прямой сброс | 🔴 **КРИТИЧНО** |
| `recup_124.ino:495` | `eev_controller.isCompressorAllowedToChange()` | Проверка разрешения | 🔴 **КРИТИЧНО** |
| `recup_124.ino:980` | `eev_controller.setDefrostTargetPosition()` | Установка позиции при оттайке | 🟡 Частично через domain |
| `var.ino:391,594` | `eev_controller.update()` | Основной цикл регулирования | 🔴 **КРИТИЧНО** |
| `var.ino:394,597` | `eev_controller.getAdaptiveTargetSH()` | Чтение адаптивного SH | 🟡 Read-only |
| `var.ino:406,609` | `eev_controller.getState()` | Чтение состояния | 🟡 Read-only |
| `var.ino:726,754` | `eev_controller.forceState()` | Принудительное состояние | 🔴 **КРИТИЧНО** |
| `ha_integration.ino:233,243,245` | Публикация MQTT | Чтение состояния | 🟡 Read-only |

**Статус**: 🔴 **НЕ ГОТОВ**. Требуется создание EEV shim-слоя.

### 3. Compressor Service Migration (FF_S4_COMPRESSOR_SERVICE = 0)

| Файл | Переменная/Функция | Текущее поведение | Риск |
|------|-------------------|-------------------|------|
| `recup_124.ino:151` | `int HZ1` | Глобальная переменная частоты | 🔴 **КРИТИЧНО** |
| `recup_124.ino:501` | `HZ1 = regulator.getResult()` | Основной регулятор | 🔴 **КРИТИЧНО** |
| `recup_124.ino:484-487` | Логика отключения при F1_min | Прямое управление HZ1 | 🔴 **КРИТИЧНО** |
| `recup_124.ino:983-993` | Управление в режиме оттайки | Прямое управление HZ1 | 🔴 **КРИТИЧНО** |
| `var.ino:103` | `sendComp1(int HZ1)` | Отправка команды компрессору | 🔴 **КРИТИЧНО** |
| `var.ino:339` | Отладочный вывод | Чтение HZ1 | 🟡 Read-only |

**Статус**: 🔴 **НЕ ГОТОВ**. Требуется создание Compressor shim-слоя.

## Критические риски

### 🔴 Рассинхронизация Defrost/EEV/Compressor
- **Проблема**: В `recup_124.ino:980` defrost напрямую устанавливает позицию EEV
- **Риск**: При включении FF_S4_EEV_SERVICE без синхронизации с defrost
- **Решение**: Создать координированный интерфейс через domain contracts

### 🔴 Глобальные зависимости HZ1
- **Проблема**: HZ1 используется в 15+ местах без инкапсуляции
- **Риск**: Нарушение фаз оттайки при изменении логики компрессора
- **Решение**: Создать CompressorState с контролируемыми переходами

### 🔴 Прямые вызовы transport API
- **Проблема**: `sendComp1()` вызывается из domain-логики
- **Риск**: Нарушение архитектурных границ
- **Решение**: Вынести transport в отдельный слой

## Готовность к миграции

| Сервис | Статус | Блокеры |
|--------|--------|---------|
| DefrostService | ✅ ГОТОВ | Нет |
| EevService | 🔴 НЕ ГОТОВ | Нет shim-слоя |
| CompressorService | 🔴 НЕ ГОТОВ | Нет shim-слоя |
| AirflowService | ⚪ НЕ АНАЛИЗИРОВАЛСЯ | - |
| HumidityService | ⚪ НЕ АНАЛИЗИРОВАЛСЯ | - |

## Следующие шаги

1. **EEV Service**: Создать `eev_legacy_shim.h` по аналогии с defrost
2. **Compressor Service**: Создать `compressor_legacy_shim.h` с инкапсуляцией HZ1
3. **Координация**: Обеспечить синхронизацию между сервисами в критических точках
4. **Transport**: Вынести Serial2/MQTT вызовы из domain-логики

---
*Сгенерировано: senior-domain-control-migrator, Sprint 4*