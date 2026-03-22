# FSM Conflict Scenarios Analysis (S4)

**Верификатор**: verifier-fsm-defrost-eev-sync  
**Фокус**: Детальный анализ конфликтных сценариев  
**Статус**: 🔴 **КРИТИЧЕСКИЕ КОНФЛИКТЫ ОБНАРУЖЕНЫ**

---

## Сценарий 1: 🔴 Defrost запуск во время EEV SAFETY_HOLD

### Текущая реализация
```cpp
// EEVController::update() - строка 124
if (sensors.defrost_mode) {
    if (current_state != EevState::DEFROST) {
        current_state = EevState::DEFROST;
        state_start_time = millis();
    }
} 

// НО! В checkSafety() - строка 560
if (current_state == EevState::SAFETY_HOLD) {
    return false; // Игнорируем проверки безопасности
}
```

### Проблема
1. **EEV в SAFETY_HOLD** (EEV закрыт на +30 шагов для защиты)
2. **Defrost запрашивает ACTIVE_DEFROST** (EEV должен открыться до 0)
3. **КОНФЛИКТ**: EEV принудительно переходит в DEFROST, игнорируя safety

### Последствия
- **Безопасность**: Нарушение защитного состояния EEV
- **Оборудование**: Возможное повреждение компрессора
- **Логика**: Недетерминированное поведение FSM

### Решение
```cpp
// Добавить guard в EEVController::update()
if (sensors.defrost_mode && current_state == EevState::SAFETY_HOLD) {
    output.status_message = "DEFROST заблокирован: EEV в SAFETY_HOLD";
    return; // Не переходим в DEFROST
}
```

---

## Сценарий 2: 🔴 Компрессор арбитраж: регулятор vs defrost

### Текущая реализация
```cpp
// recup_124.ino:501 - Основной регулятор
HZ1 = regulator.getResult();

// recup_124.ino:985-995 - Defrost FSM (выполняется ПОСЛЕ регулятора)
if (dout.isDefrosting) {
    if (dout.compressorSpeed <= 0) {
        HZ1 = 0;                    // ПЕРЕЗАПИСЫВАЕТ регулятор!
    } else if (dout.compressorSpeed <= 30) {
        HZ1 = F1_min;              // ПЕРЕЗАПИСЫВАЕТ регулятор!
    }
    // ...
}

// var.ino:487 - Отправка команды
sendComp1(HZ1); // Отправляется последнее значение
```

### Проблема
1. **Регулятор устанавливает HZ1** (например, 60 Гц)
2. **Defrost FSM перезаписывает HZ1** (например, на F1_min = 45 Гц)
3. **Конфликт**: Последний записавший побеждает без арбитража

### Trace конфликта
```
T=0ms:   regulator.getResult() → HZ1 = 60
T=5ms:   defrost logic → HZ1 = 45 (ПЕРЕЗАПИСЬ!)
T=10ms:  sendComp1(45) → компрессор получает 45 вместо 60
```

### Последствия
- **Производительность**: Неоптимальные обороты компрессора
- **Энергоэффективность**: Лишние переключения частоты
- **Предсказуемость**: Недетерминированное поведение

### Решение
```cpp
// Арбитраж с приоритетами
int getCompressorCommand() {
    if (dout.isDefrosting) {
        return calculateDefrostSpeed(dout.compressorSpeed);
    } else {
        return regulator.getResult();
    }
}
```

---

## Сценарий 3: 🔴 EEV принудительный переход прерывает defrost

### Текущая реализация
```cpp
// var.ino:754 - При выключении системы
eev_controller.forceState(EevState::IDLE);

// EEVController::forceState() - строка 964
void EEVController::forceState(EevState new_state) {
    current_state = new_state;     // ПРИНУДИТЕЛЬНО без проверок!
    state_start_time = millis();
}
```

### Проблема
1. **Defrost в ACTIVE_DEFROST** (EEV открыт, компрессор на высоких оборотах)
2. **Система выключается** → `forceState(EevState::IDLE)`
3. **КОНФЛИКТ**: EEV переходит в IDLE, но defrost продолжается

### Trace конфликта
```
T=0s:    Defrost ACTIVE_DEFROST → EEV открыт (0 шагов)
T=30s:   Пользователь выключает систему
T=30s:   var.ino:754 → forceState(IDLE)
T=30s:   EEV → IDLE (закрывается до 200 шагов)
T=35s:   Defrost продолжает работать с закрытым EEV!
```

### Последствия
- **Безопасность**: Работа компрессора с закрытым EEV
- **Оборудование**: Высокое давление в системе
- **Логика**: Рассинхронизация FSM состояний

### Решение
```cpp
void EEVController::forceState(EevState new_state) {
    // Guard: не прерывать defrost принудительными переходами
    if (current_state == EevState::DEFROST && new_state != EevState::DEFROST) {
        Serial.println("⚠️ forceState заблокирован: EEV в DEFROST");
        return;
    }
    current_state = new_state;
    state_start_time = millis();
}
```

---

## Сценарий 4: 🟡 EEV ADAPTING блокирует компрессор

### Текущая реализация
```cpp
// EEVController::isCompressorAllowedToChange() - строка 1029
if (current_state == EevState::ADAPTING) {
    return false; // Компрессор НЕ может менять обороты
}

// EEVController::handleAdaptation() - строка 540
current_state = EevState::STABILIZING; // Переход через 100ms
```

### Проблема
1. **EEV переходит в ADAPTING** (блокирует компрессор)
2. **Defrost запрашивает изменение оборотов** компрессора
3. **КОНФЛИКТ**: Компрессор заблокирован на 100ms

### Последствия
- **Задержка**: Defrost не может управлять компрессором
- **Производительность**: Неоптимальные переходы
- **Время**: Увеличение времени defrost циклов

### Решение
```cpp
// Исключение для defrost режима
bool EEVController::isCompressorAllowedToChange(const SensorData& sensors) const {
    if (sensors.defrost_mode) {
        return true; // Defrost имеет приоритет
    }
    
    if (current_state == EevState::ADAPTING) {
        return false;
    }
    return true;
}
```

---

## Сценарий 5: 🟡 Множественные sendComp1() вызовы

### Текущая реализация
```cpp
// recup_124.ino:487 - Основной цикл
sendComp1(HZ1);

// Но HZ1 может изменяться в:
// - строка 501: HZ1 = regulator.getResult()
// - строка 485: HZ1 = -1
// - строка 507: HZ1 = 0
// - строка 987: HZ1 = 0 (defrost)
// - строка 989: HZ1 = F1_min (defrost)
// - строка 1092: HZ1 = 0
```

### Проблема
1. **Множественные точки изменения HZ1**
2. **Один вызов sendComp1()** в конце цикла
3. **РИСК**: Промежуточные значения могут быть потеряны

### Trace проблемы
```
T=0ms:   HZ1 = regulator.getResult() → 60
T=1ms:   if (condition) HZ1 = 0 → 0
T=2ms:   if (defrost) HZ1 = F1_min → 45
T=3ms:   sendComp1(45) → отправляется только последнее значение
```

### Решение
```cpp
// Централизованное управление
class CompressorCommand {
    int calculateFinalCommand() {
        if (emergency_stop) return -1;
        if (defrost_active) return calculateDefrostSpeed();
        return regulator.getResult();
    }
};
```

---

## Сценарий 6: 🔴 DefrostController state vs EEV defrost_mode рассинхронизация

### Текущая реализация
```cpp
// DefrostController возвращает isDefrosting
struct DefrostOutput {
    bool isDefrosting; // Флаг процесса оттайки
};

// EEV проверяет sensors.defrost_mode
if (sensors.defrost_mode) {
    current_state = EevState::DEFROST;
}
```

### Проблема
1. **DefrostController.isDefrosting** может быть true
2. **sensors.defrost_mode** может быть false (или наоборот)
3. **КОНФЛИКТ**: Рассинхронизация флагов состояния

### Возможные причины рассинхронизации
- Разные источники флагов
- Задержки в обновлении
- Ошибки в логике маппинга

### Решение
```cpp
// Единый источник истины
struct DefrostCoordination {
    bool isActive() const { return defrost_controller.isDefrosting(); }
    EevState getRequiredEevState() const {
        return isActive() ? EevState::DEFROST : EevState::IDLE;
    }
};
```

---

## Summary: Критичность конфликтов

| Сценарий | Критичность | Блокирует | Решение |
|----------|-------------|-----------|---------|
| **Defrost vs SAFETY_HOLD** | 🔴 КРИТИЧНО | Безопасность | Guard в EEV |
| **Компрессор арбитраж** | 🔴 КРИТИЧНО | Производительность | Централизованный арбитраж |
| **forceState прерывание** | 🔴 КРИТИЧНО | Целостность FSM | Guard в forceState |
| **ADAPTING блокировка** | 🟡 СРЕДНЕ | Время defrost | Исключение для defrost |
| **Множественные sendComp1** | 🟡 СРЕДНЕ | Надежность | Централизованное управление |
| **Флаги рассинхронизация** | 🔴 КРИТИЧНО | Логика FSM | Единый источник истины |

**Вердикт**: 4 критических конфликта блокируют безопасную миграцию S4.

---
*Анализ: verifier-fsm-defrost-eev-sync*  
*Детализация: 6 сценариев, 4 критических блокера*