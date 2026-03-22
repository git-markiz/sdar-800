# Guard Order Audit Report (S4)

**Верификатор**: verifier-fsm-defrost-eev-sync  
**Фокус**: Порядок guard/check вызовов в FSM переходах  
**Статус**: 🔴 **НЕПРАВИЛЬНЫЙ ПОРЯДОК ОБНАРУЖЕН**

---

## Текущий порядок выполнения (НЕКОРРЕКТНЫЙ)

### 1. EEVController::update() - Первый проход
```cpp
// Строка 124: ПРИНУДИТЕЛЬНЫЙ переход без guard
if (sensors.defrost_mode) {
    if (current_state != EevState::DEFROST) {
        current_state = EevState::DEFROST;  // ❌ БЕЗ ПРОВЕРОК!
        state_start_time = millis();
    }
}

// Строка 138: Проверка перехода в IDLE
if (shouldTransitionToIdle(sensors) && current_state != EevState::IDLE) {
    current_state = EevState::IDLE;  // ❌ МОЖЕТ КОНФЛИКТОВАТЬ с defrost
}

// Строка 145: Проверка безопасности ПОСЛЕ переходов
if (checkSafety(sensors, output)) {  // ❌ СЛИШКОМ ПОЗДНО!
    // Safety проверки после изменения состояния
}
```

### 2. DefrostController::update() - Второй проход
```cpp
// DefrostController.h:85 - switch по состояниям
switch (currentState) {
    case DefrostState::HEATING:
        // Генерация команд БЕЗ проверки готовности EEV
        break;
    case DefrostState::ACTIVE_DEFROST:
        lastOutput.eevPosition = 0;  // ❌ БЕЗ ВАЛИДАЦИИ EEV состояния
        break;
}
```

### 3. Применение команд - Третий проход
```cpp
// recup_124.ino:980 - ПРЯМОЕ управление EEV
eev_controller.setDefrostTargetPosition(dout.eevPosition);  // ❌ БЕЗ ПРОВЕРОК!

// recup_124.ino:985-995 - ПРЯМОЕ управление компрессора
if (dout.isDefrosting) {
    HZ1 = F1_min;  // ❌ ПЕРЕЗАПИСЫВАЕТ регулятор БЕЗ АРБИТРАЖА!
}
```

---

## Проблемы текущего порядка

### ❌ 1. Safety-Last вместо Safety-First
**Текущий**: Переходы → Команды → Safety проверки  
**Правильный**: Safety проверки → Переходы → Команды

### ❌ 2. Отсутствие pre-transition validation
```cpp
// Нет проверки совместимости перед переходом
if (sensors.defrost_mode) {
    current_state = EevState::DEFROST;  // Что если EEV в SAFETY_HOLD?
}
```

### ❌ 3. Отсутствие resource arbitration
```cpp
// Множественные источники команд без арбитража
HZ1 = regulator.getResult();    // Регулятор
HZ1 = F1_min;                   // Defrost
HZ1 = 0;                        // Emergency
// Последний записавший побеждает!
```

### ❌ 4. Отсутствие post-command validation
```cpp
// Нет проверки успешности применения команд
eev_controller.setDefrostTargetPosition(dout.eevPosition);
// А что если EEV отклонил команду?
```

---

## Правильный порядок Guard/Check (ТРЕБУЕТСЯ)

### 🟢 Phase 1: Safety-First Checks
```cpp
bool performSafetyChecks(const SystemState& state) {
    // 1.1 Критические проверки безопасности
    if (state.superheat < CRITICAL_SH_MIN) {
        return false; // БЛОКИРОВАТЬ ВСЕ переходы
    }
    
    // 1.2 Проверка состояний компонентов
    if (eev_controller.getState() == EevState::FAULT) {
        return false; // EEV в аварии
    }
    
    // 1.3 Проверка системных ограничений
    if (state.condenser_temp > TEMP_LIMIT) {
        return false; // Перегрев конденсатора
    }
    
    return true; // Безопасно продолжать
}
```

### 🟢 Phase 2: Pre-Transition Validation
```cpp
bool validateTransition(EevState from, EevState to, const DefrostRequest& req) {
    // 2.1 Проверка разрешенных переходов
    if (!isTransitionAllowed(from, to)) {
        return false;
    }
    
    // 2.2 Проверка совместимости с defrost
    if (to == EevState::DEFROST && from == EevState::SAFETY_HOLD) {
        return false; // НЕ РАЗРЕШАТЬ defrost из SAFETY_HOLD
    }
    
    // 2.3 Проверка готовности ресурсов
    if (req.requiresCompressor && !isCompressorReady()) {
        return false;
    }
    
    return true;
}
```

### 🟢 Phase 3: Resource Arbitration
```cpp
CompressorCommand arbitrateCompressorCommand() {
    // 3.1 Приоритет 1: Emergency stop
    if (emergency_stop_requested) {
        return CompressorCommand::STOP;
    }
    
    // 3.2 Приоритет 2: Safety protection
    if (safety_protection_active) {
        return CompressorCommand::SAFE_MODE;
    }
    
    // 3.3 Приоритет 3: Defrost process
    if (defrost_controller.isActive()) {
        return defrost_controller.getCompressorCommand();
    }
    
    // 3.4 Приоритет 4: Normal regulation
    return regulator.getResult();
}
```

### 🟢 Phase 4: Coordinated Transitions
```cpp
bool executeCoordinatedTransition(const TransitionRequest& req) {
    // 4.1 Синхронная подготовка всех FSM
    if (!eev_controller.prepareTransition(req.eev_target)) {
        return false;
    }
    if (!defrost_controller.prepareTransition(req.defrost_target)) {
        return false;
    }
    
    // 4.2 Атомарное выполнение переходов
    eev_controller.commitTransition();
    defrost_controller.commitTransition();
    compressor_service.commitTransition();
    
    return true;
}
```

### 🟢 Phase 5: Post-Command Validation
```cpp
bool validateCommandExecution(const ExecutedCommands& commands) {
    // 5.1 Проверка применения команд EEV
    if (commands.eev_position != eev_controller.getCurrentPosition()) {
        logError("EEV command not applied");
        return false;
    }
    
    // 5.2 Проверка применения команд компрессора
    if (commands.compressor_hz != getCurrentHz()) {
        logError("Compressor command not applied");
        return false;
    }
    
    // 5.3 Проверка синхронности состояний
    if (!areStatesConsistent()) {
        logError("FSM states not synchronized");
        return false;
    }
    
    return true;
}
```

---

## Конкретные исправления кода

### 🔧 Исправление 1: EEVController::update()
```cpp
// БЫЛО (неправильный порядок):
void EEVController::update(const SensorData& sensors, ControlOutput& output) {
    if (sensors.defrost_mode) {
        current_state = EevState::DEFROST;  // ❌ БЕЗ ПРОВЕРОК
    }
    if (checkSafety(sensors, output)) {     // ❌ СЛИШКОМ ПОЗДНО
        // ...
    }
}

// ДОЛЖНО БЫТЬ (правильный порядок):
void EEVController::update(const SensorData& sensors, ControlOutput& output) {
    // 1. SAFETY FIRST
    if (!performSafetyChecks(sensors)) {
        handleEmergencyStop(output);
        return;
    }
    
    // 2. PRE-TRANSITION VALIDATION
    EevState target_state = calculateTargetState(sensors);
    if (!validateTransition(current_state, target_state, sensors)) {
        output.status_message = "Transition blocked by validation";
        return;
    }
    
    // 3. COORDINATED TRANSITION
    if (target_state != current_state) {
        executeTransition(target_state);
    }
    
    // 4. COMMAND GENERATION
    generateCommands(sensors, output);
    
    // 5. POST-COMMAND VALIDATION
    validateCommandExecution(output);
}
```

### 🔧 Исправление 2: Defrost coordination
```cpp
// БЫЛО (прямое управление):
eev_controller.setDefrostTargetPosition(dout.eevPosition);

// ДОЛЖНО БЫТЬ (координированное управление):
DefrostCoordinator coordinator;
if (coordinator.requestEevPosition(dout.eevPosition)) {
    // Команда принята EEV
} else {
    // EEV отклонил команду (например, в SAFETY_HOLD)
    handleDefrostBlocked();
}
```

### 🔧 Исправление 3: Compressor arbitration
```cpp
// БЫЛО (конфликтующие записи):
HZ1 = regulator.getResult();
if (dout.isDefrosting) {
    HZ1 = F1_min;  // ПЕРЕЗАПИСЬ!
}

// ДОЛЖНО БЫТЬ (арбитраж):
CompressorArbitrator arbitrator;
arbitrator.addRequest(PRIORITY_REGULATOR, regulator.getResult());
if (dout.isDefrosting) {
    arbitrator.addRequest(PRIORITY_DEFROST, F1_min);
}
HZ1 = arbitrator.getWinningCommand();
```

---

## Матрица приоритетов Guard Order

| Фаза | Действие | Приоритет | Блокирует при сбое |
|------|----------|-----------|-------------------|
| **1** | Safety Checks | 🔴 КРИТИЧНО | ВСЕ операции |
| **2** | Pre-Transition Validation | 🟠 ВЫСОКИЙ | Переходы FSM |
| **3** | Resource Arbitration | 🟡 СРЕДНИЙ | Конфликтующие команды |
| **4** | Coordinated Transitions | 🟡 СРЕДНИЙ | Рассинхронизацию |
| **5** | Post-Command Validation | 🟢 НИЗКИЙ | Логирование ошибок |

---

## Вердикт Guard Order: 🔴 **НЕПРАВИЛЬНЫЙ**

### Критические нарушения:
1. **Safety-Last** вместо Safety-First
2. **Отсутствие pre-transition validation**
3. **Отсутствие resource arbitration**
4. **Принудительные переходы без guard**

### Требуемые изменения:
1. Переместить safety проверки в начало
2. Добавить validation перед переходами
3. Реализовать centralized arbitration
4. Добавить post-command validation

**Блокирует**: Безопасную миграцию S4 до исправления порядка guard/check.

---
*Аудит: verifier-fsm-defrost-eev-sync*  
*Найдено нарушений: 4 критических*  
*Статус: БЛОКИРУЕТ миграцию*