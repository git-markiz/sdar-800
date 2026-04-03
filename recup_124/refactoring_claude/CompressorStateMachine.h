// CompressorStateMachine.h
// State Machine для управления жизненным циклом компрессора
#ifndef COMPRESSOR_STATE_MACHINE_H
#define COMPRESSOR_STATE_MACHINE_H

#include <Arduino.h>

// Состояния компрессора
enum class CompressorState {
    OFF,                    // Выключен
    PRESTART_CHECK,         // Предстартовая проверка
    OIL_HEATING,            // Прогрев масла (если холодно)
    STARTING,               // Запуск
    ACCELERATING,           // Плавный разгон
    RUNNING,                // Рабочий режим
    ADJUSTING,              // Корректировка оборотов
    DECELERATING,           // Плавное торможение
    STOPPING,               // Остановка
    COOLDOWN,               // Остывание после работы
    FAULT,                  // Авария
    FAULT_RECOVERY          // Восстановление после аварии
};

// Причины остановки/аварии
enum class StopReason {
    NONE,
    NORMAL_STOP,            // Нормальная остановка
    TARGET_REACHED,         // Достигнута целевая температура
    OVERHEAT,               // Перегрев
    OVERCURRENT,            // Перегрузка по току
    LOW_PRESSURE,           // Низкое давление
    HIGH_PRESSURE,          // Высокое давление
    SUPERHEAT_LOW,          // Низкий суперперегрев
    CONDENSER_OVERHEAT,     // Перегрев конденсатора
    SAFETY_TRIGGERED,       // Сработала защита
    EXTERNAL_COMMAND        // Внешняя команда
};

class CompressorStateMachine {
private:
    CompressorState current_state;
    CompressorState previous_state;
    unsigned long state_start_time;
    unsigned long state_duration;
    
    // Целевые значения
    int target_hz;
    int current_hz;
    int min_hz;
    int max_hz;
    
    // Параметры разгона/торможения
    int acceleration_rate;      // Гц/сек
    unsigned long last_change_time;
    
    // Условия запуска
    float oil_temp_min;         // Минимальная температура масла для запуска
    float ambient_temp_min;     // Минимальная температура окружения
    unsigned long min_stop_time; // Минимальное время между запусками
    
    // Таймеры
    unsigned long last_stop_time;
    unsigned long total_runtime;
    unsigned long current_run_start;
    
    // Ограничения
    static constexpr unsigned long OIL_HEAT_TIMEOUT = 300000;  // 5 минут макс прогрев
    static constexpr unsigned long STARTUP_TIMEOUT = 30000;     // 30 сек запуск
    static constexpr unsigned long ACCEL_TIMEOUT = 120000;      // 2 минуты разгон
    static constexpr unsigned long STOP_TIMEOUT = 60000;        // 1 минута на остановку
    static constexpr unsigned long COOLDOWN_TIME = 180000;      // 3 минуты остывание
    static constexpr unsigned long MIN_RUNTIME = 300000;        // 5 минут мин работа
    static constexpr unsigned long FAULT_RECOVERY_TIME = 60000; // 1 минута восстановление
    
    // Причина остановки
    StopReason stop_reason;
    String fault_description;
    
    // Статистика
    int start_count;
    int fault_count;
    int emergency_stop_count;
    unsigned long total_faults_time;
    
    // История запусков
    struct StartCycle {
        unsigned long start_time;
        unsigned long duration;
        int start_hz;
        int max_hz;
        StopReason stop_reason;
        bool completed_successfully;
    };
    
    static const int HISTORY_SIZE = 10;
    StartCycle history[HISTORY_SIZE];
    int history_index;
    int history_count;
    
    // Флаги
    bool startup_pending;
    bool emergency_stop_requested;
    bool force_stop_requested;
    
public:
    CompressorStateMachine(int min = 20, int max = 90) {
        current_state = CompressorState::OFF;
        previous_state = CompressorState::OFF;
        state_start_time = 0;
        state_duration = 0;
        
        target_hz = 0;
        current_hz = 0;
        min_hz = min;
        max_hz = max;
        
        acceleration_rate = 5;  // 5 Гц/сек по умолчанию
        last_change_time = 0;
        
        oil_temp_min = -10.0f;
        ambient_temp_min = -30.0f;
        min_stop_time = 180000;  // 3 минуты между запусками
        
        last_stop_time = 0;
        total_runtime = 0;
        current_run_start = 0;
        
        stop_reason = StopReason::NONE;
        fault_description = "";
        
        start_count = 0;
        fault_count = 0;
        emergency_stop_count = 0;
        total_faults_time = 0;
        
        history_index = 0;
        history_count = 0;
        
        startup_pending = false;
        emergency_stop_requested = false;
        force_stop_requested = false;
    }
    
    // Основной метод обновления (вызывать в loop)
    void update(int actual_hz, float driver_temp, float ambient_temp, 
                float driver_current, bool safety_ok) {
        // Обновляем текущие обороты
        current_hz = actual_hz;
        
        // Обновляем длительность состояния
        state_duration = millis() - state_start_time;
        
        // Обработка аварийной остановки
        if (emergency_stop_requested && current_state != CompressorState::FAULT) {
            transitionTo(CompressorState::FAULT);
            stop_reason = StopReason::EXTERNAL_COMMAND;
            fault_description = "Emergency stop requested";
            emergency_stop_requested = false;
            return;
        }
        
        // Обработка принудительной остановки
        if (force_stop_requested && 
            current_state != CompressorState::OFF &&
            current_state != CompressorState::STOPPING &&
            current_state != CompressorState::FAULT) {
            transitionTo(CompressorState::DECELERATING);
            stop_reason = StopReason::EXTERNAL_COMMAND;
            force_stop_requested = false;
            return;
        }
        
        // Машина состояний
        switch(current_state) {
            case CompressorState::OFF:
                handleOff(ambient_temp);
                break;
                
            case CompressorState::PRESTART_CHECK:
                handlePrestartCheck(ambient_temp, safety_ok);
                break;
                
            case CompressorState::OIL_HEATING:
                handleOilHeating(driver_temp);
                break;
                
            case CompressorState::STARTING:
                handleStarting();
                break;
                
            case CompressorState::ACCELERATING:
                handleAccelerating();
                break;
                
            case CompressorState::RUNNING:
                handleRunning(driver_temp, driver_current, safety_ok);
                break;
                
            case CompressorState::ADJUSTING:
                handleAdjusting();
                break;
                
            case CompressorState::DECELERATING:
                handleDecelerating();
                break;
                
            case CompressorState::STOPPING:
                handleStopping();
                break;
                
            case CompressorState::COOLDOWN:
                handleCooldown();
                break;
                
            case CompressorState::FAULT:
                handleFault(safety_ok);
                break;
                
            case CompressorState::FAULT_RECOVERY:
                handleFaultRecovery(safety_ok);
                break;
        }
    }
    
private:
    // Обработчики состояний
    void handleOff(float ambient_temp) {
        if (startup_pending) {
            // Проверяем минимальное время с последней остановки
            if (last_stop_time > 0 && 
                (millis() - last_stop_time) < min_stop_time) {
                unsigned long wait_time = min_stop_time - (millis() - last_stop_time);
                Serial.println("⏳ Ожидание перед запуском: " + String(wait_time / 1000) + " сек");
                return;
            }
            
            transitionTo(CompressorState::PRESTART_CHECK);
        }
    }
    
    void handlePrestartCheck(float ambient_temp, bool safety_ok) {
        // Проверка условий запуска
        if (!safety_ok) {
            Serial.println("❌ Проверка безопасности не пройдена");
            transitionTo(CompressorState::FAULT);
            stop_reason = StopReason::SAFETY_TRIGGERED;
            fault_description = "Safety check failed";
            return;
        }
        
        if (ambient_temp < ambient_temp_min) {
            Serial.println("❌ Температура окружения слишком низкая: " + 
                          String(ambient_temp, 1) + "°C");
            transitionTo(CompressorState::FAULT);
            stop_reason = StopReason::OVERHEAT;
            fault_description = "Ambient temp too low";
            return;
        }
        
        // Проверка пройдена - переход к запуску или прогреву
        if (ambient_temp < 5.0f) {
            Serial.println("🔥 Требуется прогрев масла");
            transitionTo(CompressorState::OIL_HEATING);
        } else {
            transitionTo(CompressorState::STARTING);
        }
    }
    
    void handleOilHeating(float driver_temp) {
        // Прогрев масла (если холодно)
        if (driver_temp > 10.0f || state_duration > OIL_HEAT_TIMEOUT) {
            if (state_duration > OIL_HEAT_TIMEOUT) {
                Serial.println("⏱️ Таймаут прогрева масла");
            }
            transitionTo(CompressorState::STARTING);
        }
    }
    
    void handleStarting() {
        // Запуск компрессора
        if (current_hz >= min_hz) {
            // Компрессор запустился
            current_run_start = millis();
            start_count++;
            transitionTo(CompressorState::ACCELERATING);
        } else if (state_duration > STARTUP_TIMEOUT) {
            Serial.println("❌ Таймаут запуска компрессора");
            transitionTo(CompressorState::FAULT);
            stop_reason = StopReason::SAFETY_TRIGGERED;
            fault_description = "Startup timeout";
        }
    }
    
    void handleAccelerating() {
        // Плавный разгон до целевых оборотов
        if (current_hz >= target_hz) {
            transitionTo(CompressorState::RUNNING);
        } else if (state_duration > ACCEL_TIMEOUT) {
            Serial.println("⏱️ Таймаут разгона, переход в рабочий режим");
            transitionTo(CompressorState::RUNNING);
        }
    }
    
    void handleRunning(float driver_temp, float driver_current, bool safety_ok) {
        // Рабочий режим - мониторинг параметров
        
        // Проверка безопасности
        if (!safety_ok) {
            Serial.println("🚨 Сработала защита в рабочем режиме");
            transitionTo(CompressorState::FAULT);
            stop_reason = StopReason::SAFETY_TRIGGERED;
            return;
        }
        
        // Проверка перегрева драйвера
        if (driver_temp > 80.0f) {
            Serial.println("🚨 Перегрев драйвера: " + String(driver_temp, 1) + "°C");
            transitionTo(CompressorState::FAULT);
            stop_reason = StopReason::OVERHEAT;
            fault_description = "Driver overheat";
            return;
        }
        
        // Проверка перегрузки по току
        if (driver_current > 15.0f) {
            Serial.println("🚨 Перегрузка по току: " + String(driver_current, 1) + " А");
            transitionTo(CompressorState::FAULT);
            stop_reason = StopReason::OVERCURRENT;
            fault_description = "Overcurrent";
            return;
        }
        
        // Проверка изменения целевых оборотов
        if (abs(current_hz - target_hz) > 5) {
            transitionTo(CompressorState::ADJUSTING);
        }
    }
    
    void handleAdjusting() {
        // Корректировка оборотов
        if (abs(current_hz - target_hz) <= 2) {
            transitionTo(CompressorState::RUNNING);
        }
    }
    
    void handleDecelerating() {
        // Плавное торможение
        if (current_hz <= min_hz || target_hz == 0) {
            transitionTo(CompressorState::STOPPING);
        }
    }
    
    void handleStopping() {
        // Остановка компрессора
        if (current_hz == 0 || state_duration > STOP_TIMEOUT) {
            // Компрессор остановлен
            if (current_run_start > 0) {
                total_runtime += (millis() - current_run_start);
            }
            
            // Сохраняем в историю
            saveToHistory();
            
            transitionTo(CompressorState::COOLDOWN);
        }
    }
    
    void handleCooldown() {
        // Остывание после работы
        if (state_duration > COOLDOWN_TIME) {
            last_stop_time = millis();
            transitionTo(CompressorState::OFF);
        }
    }
    
    void handleFault(bool safety_ok) {
        // Режим аварии
        fault_count++;
        emergency_stop_count++;
        
        // Принудительная остановка
        target_hz = 0;
        
        if (state_duration > FAULT_RECOVERY_TIME) {
            if (safety_ok) {
                transitionTo(CompressorState::FAULT_RECOVERY);
            }
        }
    }
    
    void handleFaultRecovery(bool safety_ok) {
        // Восстановление после аварии
        if (!safety_ok) {
            transitionTo(CompressorState::FAULT);
            return;
        }
        
        if (state_duration > FAULT_RECOVERY_TIME) {
            Serial.println("✅ Восстановление после аварии завершено");
            stop_reason = StopReason::NONE;
            fault_description = "";
            transitionTo(CompressorState::OFF);
        }
    }
    
    // Переход между состояниями
    void transitionTo(CompressorState new_state) {
        previous_state = current_state;
        current_state = new_state;
        state_start_time = millis();
        state_duration = 0;
        
        Serial.println("🔄 Compressor: " + getStateName(previous_state) + 
                      " → " + getStateName(new_state));
    }
    
    // Сохранение в историю
    void saveToHistory() {
        if (current_run_start == 0) return;
        
        StartCycle cycle;
        cycle.start_time = current_run_start;
        cycle.duration = millis() - current_run_start;
        cycle.start_hz = min_hz;
        cycle.max_hz = target_hz;
        cycle.stop_reason = stop_reason;
        cycle.completed_successfully = (stop_reason == StopReason::NORMAL_STOP || 
                                        stop_reason == StopReason::TARGET_REACHED);
        
        history[history_index] = cycle;
        history_index = (history_index + 1) % HISTORY_SIZE;
        if (history_count < HISTORY_SIZE) history_count++;
    }
    
public:
    // Управление компрессором
    void start(int hz) {
        if (current_state == CompressorState::OFF) {
            target_hz = constrain(hz, min_hz, max_hz);
            startup_pending = true;
            Serial.println("▶️ Запуск компрессора на " + String(target_hz) + " Гц");
        }
    }
    
    void stop(StopReason reason = StopReason::NORMAL_STOP) {
        if (isRunning()) {
            stop_reason = reason;
            force_stop_requested = true;
            Serial.println("⏹️ Остановка компрессора: " + getStopReasonName(reason));
        }
    }
    
    void emergencyStop(String description = "") {
        emergency_stop_requested = true;
        fault_description = description;
        Serial.println("🚨 АВАРИЙНАЯ ОСТАНОВКА: " + description);
    }
    
    void setTarget(int hz) {
        if (isRunning()) {
            target_hz = constrain(hz, min_hz, max_hz);
        }
    }
    
    // Получение рекомендованных оборотов для плавного изменения
    int getRecommendedHz() {
        unsigned long now = millis();
        if (last_change_time == 0) {
            last_change_time = now;
            return current_hz;
        }
        
        unsigned long dt = now - last_change_time;
        if (dt < 1000) return current_hz; // Минимум 1 сек между изменениями
        
        last_change_time = now;
        int delta = acceleration_rate * dt / 1000;
        
        if (current_hz < target_hz) {
            return min(current_hz + delta, target_hz);
        } else if (current_hz > target_hz) {
            return max(current_hz - delta, target_hz);
        }
        
        return current_hz;
    }
    
    // Проверки состояния
    bool isRunning() const {
        return (current_state == CompressorState::RUNNING ||
                current_state == CompressorState::ACCELERATING ||
                current_state == CompressorState::ADJUSTING);
    }
    
    bool isStopped() const {
        return current_state == CompressorState::OFF;
    }
    
    bool isFaulted() const {
        return (current_state == CompressorState::FAULT ||
                current_state == CompressorState::FAULT_RECOVERY);
    }
    
    bool canStart() const {
        if (current_state != CompressorState::OFF) return false;
        if (last_stop_time > 0 && 
            (millis() - last_stop_time) < min_stop_time) return false;
        return true;
    }
    
    unsigned long getTimeToStart() const {
        if (last_stop_time == 0) return 0;
        unsigned long elapsed = millis() - last_stop_time;
        if (elapsed >= min_stop_time) return 0;
        return min_stop_time - elapsed;
    }
    
    // Геттеры
    CompressorState getCurrentState() const { return current_state; }
    int getCurrentHz() const { return current_hz; }
    int getTargetHz() const { return target_hz; }
    StopReason getStopReason() const { return stop_reason; }
    String getFaultDescription() const { return fault_description; }
    
    String getCurrentStateName() const {
        return getStateName(current_state);
    }
    
    String getStateName(CompressorState state) const {
        switch(state) {
            case CompressorState::OFF: return "Off";
            case CompressorState::PRESTART_CHECK: return "PrestartCheck";
            case CompressorState::OIL_HEATING: return "OilHeating";
            case CompressorState::STARTING: return "Starting";
            case CompressorState::ACCELERATING: return "Accelerating";
            case CompressorState::RUNNING: return "Running";
            case CompressorState::ADJUSTING: return "Adjusting";
            case CompressorState::DECELERATING: return "Decelerating";
            case CompressorState::STOPPING: return "Stopping";
            case CompressorState::COOLDOWN: return "Cooldown";
            case CompressorState::FAULT: return "FAULT";
            case CompressorState::FAULT_RECOVERY: return "FaultRecovery";
            default: return "Unknown";
        }
    }
    
    String getStopReasonName(StopReason reason) const {
        switch(reason) {
            case StopReason::NONE: return "None";
            case StopReason::NORMAL_STOP: return "Normal";
            case StopReason::TARGET_REACHED: return "TargetReached";
            case StopReason::OVERHEAT: return "Overheat";
            case StopReason::OVERCURRENT: return "Overcurrent";
            case StopReason::LOW_PRESSURE: return "LowPressure";
            case StopReason::HIGH_PRESSURE: return "HighPressure";
            case StopReason::SUPERHEAT_LOW: return "SuperheatLow";
            case StopReason::CONDENSER_OVERHEAT: return "CondenserOverheat";
            case StopReason::SAFETY_TRIGGERED: return "SafetyTriggered";
            case StopReason::EXTERNAL_COMMAND: return "ExternalCommand";
            default: return "Unknown";
        }
    }
    
    // Настройки
    void setAccelerationRate(int rate) {
        acceleration_rate = constrain(rate, 1, 20);
    }
    
    void setLimits(int min, int max) {
        min_hz = min;
        max_hz = max;
    }
    
    // Статистика
    void printStatistics() {
        Serial.println("╔══════════════════════════════════════════╗");
        Serial.println("║     СТАТИСТИКА КОМПРЕССОРА               ║");
        Serial.println("╠══════════════════════════════════════════╣");
        Serial.println("  Состояние: " + getCurrentStateName());
        Serial.println("  Обороты: " + String(current_hz) + "/" + String(target_hz) + " Гц");
        Serial.println("  Запусков: " + String(start_count));
        Serial.println("  Аварий: " + String(fault_count));
        Serial.println("  Общее время: " + String(total_runtime / 3600000) + " ч");
        
        if (!canStart()) {
            Serial.println("  До запуска: " + String(getTimeToStart() / 1000) + " сек");
        }
        
        Serial.println("╚══════════════════════════════════════════╝");
    }
    
    // MQTT публикация
    void publishToMQTT(const char* base_topic, 
                       void (*publish_func)(const char*, const char*)) {
        String base = String(base_topic) + "compressor/";
        
        publish_func((base + "state").c_str(), getCurrentStateName().c_str());
        publish_func((base + "current_hz").c_str(), String(current_hz).c_str());
        publish_func((base + "target_hz").c_str(), String(target_hz).c_str());
        publish_func((base + "is_running").c_str(), isRunning() ? "true" : "false");
        publish_func((base + "is_faulted").c_str(), isFaulted() ? "true" : "false");
        publish_func((base + "start_count").c_str(), String(start_count).c_str());
        publish_func((base + "fault_count").c_str(), String(fault_count).c_str());
    }
};

#endif // COMPRESSOR_STATE_MACHINE_H
