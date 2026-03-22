# FSM Defrost ↔ EEV Sync Verification Report (S4)

**Верификатор**: verifier-fsm-defrost-eev-sync  
**Дата**: 2026-03-22  
**Инвариант**: FF_S4_* = 0 → поведение идентично baseline  
**Статус**: 🔴 **FAIL** - критические блокеры найдены

---

## 1. FSM Sync Matrix

### DefrostController FSM States
| Состояние | Компрессор | EEV позиция | 4-way valve | Outdoor fan | Indoor fan |
|-----------|------------|-------------|-------------|-------------|------------|
| **HEATING** | 50% (normal) | 120 (normal) | false (heat) | true | true |
| **PRE_DEFROST** | 45% (low) | 250 (closed) | false (heat) | false | true |
| **SWITCH_OVER** | 0% (stop) | 250 (closed) | true (cool) | false | true |
| **ACTIVE_DEFROST** | 80% (high) | 0 (open) | true (cool) | false | false |
| **DRAIN_BACK** | 0% (stop) | 250 (closed) | true (cool) | false | false |
| **POST_DEFROST_WAIT** | 50% (normal) | 120 (normal) | false (heat) | false | true |

### EEVController FSM States  
| Состояние | EEV поведение | Defrost режим | Компрессор разрешен |
|-----------|---------------|---------------|-------------------|
| **IDLE** | → idle_position (200) | ❌ Игнорирует defrost_mode | ✅ Да |
| **STARTUP** | По таблице (150→105) | ❌ Игнорирует defrost_mode | ✅ Да |
| **STABILIZING** | Ожидание стабилизации | ❌ Игнорирует defrost_mode | ✅ Да |
| **RUNNING** | PID регулирование | ❌ Игнорирует defrost_mode | ✅ Да |
| **ADAPTING** | Защитное закрытие +15 | ❌ Игнорирует defrost_mode | ❌ Нет |
| **SAFETY_HOLD** | Закрыт +30 от аварии | ❌ Игнорирует defrost_mode | ❌ Нет |
| **FAULT** | Без изменений | ❌ Игнорирует defrost_mode | ❌ Нет |
| **DEFROST** | → defrost_target_position | ✅ Принудительно при sensors.defrost_mode | ❌ Нет |

---

## 2. Resource Ownership Matrix

| Ресурс | Baseline владелец | S4 владелец | Конфликт | Статус |
|--------|------------------|-------------|----------|---------|
| **Defrost FSM** | `defrost_controller` | `DefrostService` | ✅ Нет | ✅ ГОТОВ |
| **EEV позиция** | `eev_controller` | `eev_controller` | 🔴 Defrost прямой доступ | 🔴 БЛОКЕР |
| **EEV состояние** | `eev_controller` | `eev_controller` | 🟡 var.ino forceState | 🟡 РИСК |
| **Компрессор HZ1** | Глобальная переменная | Глобальная переменная | 🔴 15+ прямых доступов | 🔴 БЛОКЕР |
| **4-way valve** | DefrostController | DefrostController | ✅ Нет | ✅ ОК |
| **Вентиляторы** | DefrostController | DefrostController | ✅ Нет | ✅ ОК |

---

## 3. Критические конфликты синхронизации

### 🔴 БЛОКЕР 1: Нарушение границ EEV координации

**Файл**: `recup_124.ino:980`
```cpp
// ПРЯМОЕ нарушение инкапсуляции EEV
eev_controller.setDefrostTargetPosition(dout.eevPosition);
```

**Проблема**: DefrostController напрямую управляет EEV через глобальный объект
- Нарушает принцип единственной ответственности
- EEV не может контролировать свои переходы состояний
- Отсутствует валидация defrost команд

**Решение**: Координированный интерфейс через domain contracts

### 🔴 БЛОКЕР 2: Рассинхронизация Defrost ↔ Compressor

**Файл**: `recup_124.ino:985-995`
```cpp
if (dout.isDefrosting) {
  if (dout.compressorSpeed <= 0) {
    HZ1 = 0;                    // Прямое управление глобальной переменной
  } else if (dout.compressorSpeed <= 30) {
    HZ1 = F1_min;              // Нарушение инкапсуляции
  } else if (dout.compressorSpeed >= 80) {
    HZ1 = F1_max;              // Множественные точки управления
  } else {
    HZ1 = F1_min + (dout.compressorSpeed - 30) * (F1_max - F1_min) / 50;
  }
}
```

**Проблема**: Defrost FSM напрямую управляет компрессором
- 15+ мест прямого доступа к HZ1
- Конфликты с основным регулятором (строка 501)
- Отсутствие арбитража между источниками команд

### 🔴 БЛОКЕР 3: EEV принудительные состояния нарушают FSM

**Файл**: `var.ino:726,754`
```cpp
// Принудительные переходы без учета defrost
eev_controller.forceState(EevState::STARTUP);  // При включении
eev_controller.forceState(EevState::IDLE);     // При выключении
```

**Проблема**: Внешние принудительные переходы EEV
- Могут прервать defrost процесс
- Нарушают логику EEV FSM
- Отсутствует проверка текущего состояния

---

## 4. Guard Order Audit

### Текущий порядок проверок (НЕКОРРЕКТНЫЙ)

1. **EEV update()** → проверка `sensors.defrost_mode` → принудительный переход в DEFROST
2. **Defrost update()** → расчет команд → установка `eev_controller.setDefrostTargetPosition()`
3. **Компрессор** → прямое управление `HZ1` без координации с EEV

### Правильный порядок (ТРЕБУЕТСЯ)

1. **Safety checks FIRST** → проверка критических состояний
2. **Resource arbitration** → определение приоритетного владельца
3. **Coordinated transitions** → синхронные переходы FSM
4. **Command validation** → проверка совместимости команд

---

## 5. Conflict Scenarios Report

### Сценарий 1: Defrost во время EEV SAFETY_HOLD
**Текущее поведение**:
- EEV в SAFETY_HOLD (EEV закрыт для защиты)
- Defrost запрашивает ACTIVE_DEFROST (EEV должен открыться)
- **КОНФЛИКТ**: EEV игнорирует defrost_mode в SAFETY_HOLD

**Ожидаемое поведение**: Defrost должен быть заблокирован до выхода из SAFETY_HOLD

### Сценарий 2: Компрессор конфликт регулятор vs defrost
**Текущее поведение**:
- Основной регулятор: `HZ1 = regulator.getResult()` (строка 501)
- Defrost FSM: `HZ1 = F1_min` (строка 989)
- **КОНФЛИКТ**: Последний записавший побеждает

**Ожидаемое поведение**: Арбитраж с приоритетом defrost

### Сценарий 3: EEV принудительный переход во время defrost
**Текущее поведение**:
- Defrost в ACTIVE_DEFROST (EEV должен быть открыт)
- var.ino вызывает `forceState(EevState::IDLE)` при выключении
- **КОНФЛИКТ**: EEV переходит в IDLE, прерывая defrost

**Ожидаемое поведение**: Защита от принудительных переходов во время defrost

---

## 6. Инвариант FF_S4_* = 0 проверка

### ✅ PASS: DefrostService shim
```cpp
// При FF_S4_DEFROST_SERVICE = 0
#define DEFROST_UPDATE(t, d) (defrost_controller.update((t), (d)))
```
**Результат**: Поведение идентично baseline

### 🔴 FAIL: EEV Service отсутствует
- Нет shim для EEV
- Нет FF_S4_EEV_SERVICE флага
- Миграция EEV не готова

### 🔴 FAIL: Compressor Service отсутствует  
- Нет shim для компрессора
- Нет FF_S4_COMPRESSOR_SERVICE флага
- Миграция компрессора не готова

---

## 7. Sync Gate Verdict: 🔴 **NO-GO**

### Blocking Findings

1. **🔴 КРИТИЧНО**: Нарушение границ EEV координации
   - **Файл**: recup_124.ino:980
   - **Риск**: Рассинхронизация defrost ↔ EEV
   - **Блокирует**: Безопасную миграцию EEV Service

2. **🔴 КРИТИЧНО**: Множественное управление HZ1
   - **Файлы**: recup_124.ino:501,985-995, var.ino:736,812,934,1092,1152
   - **Риск**: Конфликты компрессорных команд
   - **Блокирует**: Миграцию Compressor Service

3. **🔴 КРИТИЧНО**: Принудительные переходы EEV без guard
   - **Файлы**: var.ino:726,754
   - **Риск**: Прерывание defrost процесса
   - **Блокирует**: Корректную работу EEV FSM

### Required Actions (блокирующие)

1. **Создать EEV coordination interface**
   ```cpp
   // Вместо прямого вызова
   eev_controller.setDefrostTargetPosition(dout.eevPosition);
   
   // Через координированный интерфейс
   DefrostCoordinator::requestEevPosition(dout.eevPosition);
   ```

2. **Инкапсулировать HZ1 управление**
   ```cpp
   // Вместо прямого доступа
   HZ1 = F1_min;
   
   // Через service interface
   CompressorService::setDefrostMode(F1_min);
   ```

3. **Добавить guard для EEV forceState**
   ```cpp
   // Проверка перед принудительным переходом
   if (!eev_controller.isDefrostActive()) {
     eev_controller.forceState(EevState::IDLE);
   }
   ```

---

## 8. Рекомендации для следующих спринтов

### Приоритет 1 (S5): EEV Service миграция
1. Создать `eev_legacy_shim.h` по аналогии с defrost
2. Реализовать координированный интерфейс defrost ↔ EEV
3. Добавить guard проверки для принудительных переходов

### Приоритет 2 (S6): Compressor Service миграция  
1. Создать `compressor_legacy_shim.h`
2. Инкапсулировать все доступы к HZ1
3. Реализовать арбитраж команд (регулятор vs defrost)

### Приоритет 3 (S7): Transport layer изоляция
1. Вынести `sendComp1()` из domain логики
2. Создать transport contracts для Serial2/MQTT

---

**Заключение**: Sprint 4 НЕ ГОТОВ к production из-за критических конфликтов FSM синхронизации. DefrostService готов, но EEV и Compressor миграции требуют архитектурных изменений для безопасной координации.

---
*Верификация: verifier-fsm-defrost-eev-sync*  
*Время анализа: 15 минут*  
*Найдено блокеров: 3 критических*