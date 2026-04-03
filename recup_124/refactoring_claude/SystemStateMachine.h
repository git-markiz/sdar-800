// SystemStateMachine.h
// State Machine для управления главным режимом работы системы
#ifndef SYSTEM_STATE_MACHINE_H
#define SYSTEM_STATE_MACHINE_H

#include <Arduino.h>

// Режимы работы системы
enum class SystemMode {
    OFF,                    // Система выключена
    IDLE,                   // Ожидание (включена, но не работает)
    STARTING,               // Запуск системы
    HEATING,                // Режим нагрева (тепловой насос)
    COOLING,                // Режим охлаждения
    VENTILATION,            // Режим вентиляции (без компрессора)
    DEFROSTING,             // Режим оттайки
    STANDBY,                // Поддержание (достигнута целевая температура)
    STOPPING,               // Остановка системы
    FAULT,                  // Авария
    FAULT_RECOVERY,         // Восстановление после аварии
    EMERGENCY_SHUTDOWN      // Аварийное отключение
};

// Причины изменения режима
enum class ModeChangeReason {
    NONE,
    USER_COMMAND,           // Команда пользователя
    TEMPERATURE,            // Температура
    SCHEDULE,               // Расписание
    DEFROST_NEEDED,         // Требуется оттайка
    SAFETY_TRIGGERED,       // Сработала защита
    POWER_SAVE,             // Энергосбережение
    TARGET_REACHED,         // Достигнута цель
    EXTERNAL_CONDITION      // Внешние условия
};

class SystemStateMachine {
private:
    SystemMode current_mode;
    SystemMode previous_mode;
    SystemMode mode_before_defrost;  // Режим до оттайки
    unsigned long mode_start_time;
    unsigned long mode_duration;
    
    // Параметры системы
    float target_temperature;
    float current_temperature;
    float temperature_hysteresis;
    
    // Режим работы компрессора (heat/cool)
    bool heating_mode;
    bool cooling_mode;
    
    // Разрешения
    bool user_enabled;              // Разрешение от пользователя
    bool schedule_enabled;          // Разрешение по расписанию
    bool safety_ok;                 // Все защиты в норме
    
    // Таймеры и ограничения
    unsigned long last_mode_change;
    static constexpr unsigned long MIN_MODE_CHANGE_INTERVAL = 60000;  // 1 минута между сменами
    static constexpr unsigned long STARTUP_TIME = 30000;               // 30 сек запуск
    static constexpr unsigned long SHUTDOWN_TIME = 30000;              // 30 сек остановка
    static constexpr unsigned long STANDBY_TIMEOUT = 300000;           // 5 минут в standby
    static constexpr unsigned long FAULT_RECOVERY_TIME = 60000;        // 1 минута восстановление
    
    // Счетчики аварий
    int fault_count;
    int consecutive_faults;
    unsigned long last_fault_time;
    static constexpr int MAX_CONSECUTIVE_FAULTS = 3;
    
    // Причина изменения режима
    ModeChangeReason change_reason;
    String status_message;
    
    // Статистика
    struct ModeStatistics {
        unsigned long total_time;
        int enter_count;
    };
    
    ModeStatistics stats[12];  // По одной для каждого режима
    
    // История изменений режима
    struct ModeChange {
        unsigned long timestamp;
        SystemMode from_mode;
        SystemMode to_mode;
        ModeChangeReason reason;
    };
    
    static const int HISTORY_SIZE = 20;
    ModeChange history[HISTORY_SIZE];
    int history_index;
    int history_count;
    
public:
    SystemStateMachine() {
        current_mode = SystemMode::OFF;
        previous_mode = SystemMode::OFF;
        mode_before_defrost = SystemMode::OFF;
        mode_start_time = 0;
        mode_duration = 0;
        
        target_temperature = 22.0f;
        current_temperature = 20.0f;
        temperature_hysteresis = 1.0f;
        
        heating_mode = false;
        cooling_mode = false;
        
        user_enabled = false;
        schedule_enabled = true;
        safety_ok = true;
        
        last_mode_change = 0;
        
        fault_count = 0;
        consecutive_faults = 0;
        last_fault_time = 0;
        
        change_reason = ModeChangeReason::NONE;
        status_message = "System initialized";
        
        // Инициализация статистики
        for (int i = 0; i < 12; i++) {
            stats[i].total_time = 0;
            stats[i].enter_count = 0;
        }
        
        history_index = 0;
        history_count = 0;
    }
    
    // Основной метод обновления
    void update(float temp_current, float temp_target, bool safety_state,
                bool defrost_active, bool compressor_running) {
        current_temperature = temp_current;
        target_temperature = temp_target;
        safety_ok = safety_state;
        
        // Обновляем длительность режима
        mode_duration = millis() - mode_start_time;
        
        // Обновляем статистику
        int mode_idx = (int)current_mode;
        if (mode_idx >= 0 && mode_idx < 12) {
            stats[mode_idx].total_time += (millis() - last_mode_change);
        }
        last_mode_change = millis();
        
        // Машина состояний
        switch(current_mode) {
            case SystemMode::OFF:
                handleOff();
                break;
                
            case SystemMode::IDLE:
                handleIdle();
                break;
                
            case SystemMode::STARTING:
                handleStarting();
                break;
                
            case SystemMode::HEATING:
                handleHeating(defrost_active);
                break;
                
            case SystemMode::COOLING:
                handleCooling(defrost_active);
                break;
                
            case SystemMode::VENTILATION:
                handleVentilation();
                break;
                
            case SystemMode::DEFROSTING:
                handleDefrosting(defrost_active);
                break;
                
            case SystemMode::STANDBY:
                handleStandby();
                break;
                
            case SystemMode::STOPPING:
                handleStopping();
                break;
                
            case SystemMode::FAULT:
                handleFault();
                break;
                
            case SystemMode::FAULT_RECOVERY:
                handleFaultRecovery();
                break;
                
            case SystemMode::EMERGENCY_SHUTDOWN:
                handleEmergencyShutdown();
                break;
        }
    }
    
private:
    // Обработчики состояний
    void handleOff() {
        heating_mode = false;
        cooling_mode = false;
        
        // Проверка команды на включение
        if (user_enabled && schedule_enabled && safety_ok) {
            transitionTo(SystemMode::IDLE, ModeChangeReason::USER_COMMAND);
        }
    }
    
    void handleIdle() {
        // Ожидание - система включена но не работает
        if (!user_enabled || !schedule_enabled) {
            transitionTo(SystemMode::STOPPING, ModeChangeReason::USER_COMMAND);
            return;
        }
        
        if (!safety_ok) {
            transitionTo(SystemMode::FAULT, ModeChangeReason::SAFETY_TRIGGERED);
            return;
        }
        
        // Проверка необходимости работы
        float error = current_temperature - target_temperature;
        
        if (error < -temperature_hysteresis) {
            // Холодно - нужен нагрев
            transitionTo(SystemMode::STARTING, ModeChangeReason::TEMPERATURE);
            heating_mode = true;
            cooling_mode = false;
        }
        else if (error > temperature_hysteresis) {
            // Жарко - нужно охлаждение
            transitionTo(SystemMode::STARTING, ModeChangeReason::TEMPERATURE);
            heating_mode = false;
            cooling_mode = true;
        }
    }
    
    void handleStarting() {
        // Запуск системы
        if (!safety_ok) {
            transitionTo(SystemMode::FAULT, ModeChangeReason::SAFETY_TRIGGERED);
            return;
        }
        
        if (mode_duration > STARTUP_TIME) {
            // Запуск завершен - переходим в рабочий режим
            if (heating_mode) {
                transitionTo(SystemMode::HEATING, ModeChangeReason::TEMPERATURE);
            } else if (cooling_mode) {
                transitionTo(SystemMode::COOLING, ModeChangeReason::TEMPERATURE);
            } else {
                transitionTo(SystemMode::VENTILATION, ModeChangeReason::EXTERNAL_CONDITION);
            }
        }
    }
    
    void handleHeating(bool defrost_active) {
        // Режим нагрева
        if (!user_enabled || !schedule_enabled) {
            transitionTo(SystemMode::STOPPING, ModeChangeReason::USER_COMMAND);
            return;
        }
        
        if (!safety_ok) {
            transitionTo(SystemMode::FAULT, ModeChangeReason::SAFETY_TRIGGERED);
            return;
        }
        
        // Проверка оттайки
        if (defrost_active) {
            mode_before_defrost = SystemMode::HEATING;
            transitionTo(SystemMode::DEFROSTING, ModeChangeReason::DEFROST_NEEDED);
            return;
        }
        
        // Проверка достижения целевой температуры
        if (current_temperature >= target_temperature) {
            transitionTo(SystemMode::STANDBY, ModeChangeReason::TARGET_REACHED);
        }
    }
    
    void handleCooling(bool defrost_active) {
        // Режим охлаждения
        if (!user_enabled || !schedule_enabled) {
            transitionTo(SystemMode::STOPPING, ModeChangeReason::USER_COMMAND);
            return;
        }
        
        if (!safety_ok) {
            transitionTo(SystemMode::FAULT, ModeChangeReason::SAFETY_TRIGGERED);
            return;
        }
        
        // При охлаждении обычно оттайки не требуется
        
        // Проверка достижения целевой температуры
        if (current_temperature <= target_temperature) {
            transitionTo(SystemMode::STANDBY, ModeChangeReason::TARGET_REACHED);
        }
    }
    
    void handleVentilation() {
        // Режим вентиляции (без компрессора)
        if (!user_enabled) {
            transitionTo(SystemMode::STOPPING, ModeChangeReason::USER_COMMAND);
            return;
        }
        
        // Проверка необходимости нагрева/охлаждения
        float error = current_temperature - target_temperature;
        
        if (abs(error) > temperature_hysteresis * 2) {
            // Требуется компрессор
            transitionTo(SystemMode::IDLE, ModeChangeReason::TEMPERATURE);
        }
    }
    
    void handleDefrosting(bool defrost_active) {
        // Режим оттайки
        if (!defrost_active) {
            // Оттайка завершена - возврат в предыдущий режим
            if (mode_before_defrost == SystemMode::HEATING) {
                transitionTo(SystemMode::HEATING, ModeChangeReason::DEFROST_NEEDED);
            } else {
                transitionTo(SystemMode::IDLE, ModeChangeReason::DEFROST_NEEDED);
            }
        }
    }
    
    void handleStandby() {
        // Поддержание температуры
        if (!user_enabled || !schedule_enabled) {
            transitionTo(SystemMode::STOPPING, ModeChangeReason::USER_COMMAND);
            return;
        }
        
        if (!safety_ok) {
            transitionTo(SystemMode::FAULT, ModeChangeReason::SAFETY_TRIGGERED);
            return;
        }
        
        // Проверка отклонения температуры
        float error = current_temperature - target_temperature;
        
        if (abs(error) > temperature_hysteresis) {
            // Температура вышла за пределы - возврат к работе
            transitionTo(SystemMode::IDLE, ModeChangeReason::TEMPERATURE);
        }
        
        // Таймаут standby - переход в ventilation для экономии
        if (mode_duration > STANDBY_TIMEOUT) {
            transitionTo(SystemMode::VENTILATION, ModeChangeReason::POWER_SAVE);
        }
    }
    
    void handleStopping() {
        // Остановка системы
        heating_mode = false;
        cooling_mode = false;
        
        if (mode_duration > SHUTDOWN_TIME) {
            transitionTo(SystemMode::OFF, ModeChangeReason::USER_COMMAND);
        }
    }
    
    void handleFault() {
        // Аварийный режим
        heating_mode = false;
        cooling_mode = false;
        
        fault_count++;
        consecutive_faults++;
        last_fault_time = millis();
        
        if (consecutive_faults >= MAX_CONSECUTIVE_FAULTS) {
            Serial.println("🚨 Превышено количество последовательных аварий!");
            transitionTo(SystemMode::EMERGENCY_SHUTDOWN, ModeChangeReason::SAFETY_TRIGGERED);
            return;
        }
        
        if (mode_duration > FAULT_RECOVERY_TIME) {
            if (safety_ok) {
                transitionTo(SystemMode::FAULT_RECOVERY, ModeChangeReason::SAFETY_TRIGGERED);
            }
        }
    }
    
    void handleFaultRecovery() {
        // Восстановление после аварии
        if (!safety_ok) {
            transitionTo(SystemMode::FAULT, ModeChangeReason::SAFETY_TRIGGERED);
            return;
        }
        
        if (mode_duration > FAULT_RECOVERY_TIME) {
            Serial.println("✅ Восстановление после аварии завершено");
            consecutive_faults = 0;  // Сброс счетчика последовательных аварий
            transitionTo(SystemMode::IDLE, ModeChangeReason::SAFETY_TRIGGERED);
        }
    }
    
    void handleEmergencyShutdown() {
        // Аварийное отключение - требует ручного вмешательства
        heating_mode = false;
        cooling_mode = false;
        
        status_message = "EMERGENCY SHUTDOWN - Manual reset required";
        
        // Можно выйти только при явном сбросе
    }
    
    // Переход между режимами
    void transitionTo(SystemMode new_mode, ModeChangeReason reason) {
        // Проверка минимального интервала между сменами (кроме аварий)
        if (reason != ModeChangeReason::SAFETY_TRIGGERED &&
            reason != ModeChangeReason::DEFROST_NEEDED) {
            if ((millis() - mode_start_time) < MIN_MODE_CHANGE_INTERVAL) {
                Serial.println("⏳ Слишком частая смена режима");
                return;
            }
        }
        
        // Сохраняем в историю
        saveToHistory(new_mode, reason);
        
        previous_mode = current_mode;
        current_mode = new_mode;
        change_reason = reason;
        mode_start_time = millis();
        mode_duration = 0;
        
        // Обновляем счетчик входов в режим
        int mode_idx = (int)new_mode;
        if (mode_idx >= 0 && mode_idx < 12) {
            stats[mode_idx].enter_count++;
        }
        
        Serial.println("🔄 System: " + getModeName(previous_mode) + 
                      " → " + getModeName(new_mode) +
                      " (" + getReasonName(reason) + ")");
    }
    
    // Сохранение в историю
    void saveToHistory(SystemMode new_mode, ModeChangeReason reason) {
        ModeChange change;
        change.timestamp = millis();
        change.from_mode = current_mode;
        change.to_mode = new_mode;
        change.reason = reason;
        
        history[history_index] = change;
        history_index = (history_index + 1) % HISTORY_SIZE;
        if (history_count < HISTORY_SIZE) history_count++;
    }
    
public:
    // Управление системой
    void turnOn() {
        if (current_mode == SystemMode::OFF) {
            user_enabled = true;
            Serial.println("▶️ Система включена");
        }
    }
    
    void turnOff() {
        if (current_mode != SystemMode::OFF && 
            current_mode != SystemMode::STOPPING) {
            user_enabled = false;
            Serial.println("⏹️ Система выключается");
        }
    }
    
    void setHeatingMode() {
        heating_mode = true;
        cooling_mode = false;
    }
    
    void setCoolingMode() {
        heating_mode = false;
        cooling_mode = true;
    }
    
    void setTargetTemperature(float temp) {
        target_temperature = temp;
        Serial.println("🎯 Целевая температура: " + String(temp, 1) + "°C");
    }
    
    void emergencyShutdown(String reason) {
        status_message = reason;
        transitionTo(SystemMode::EMERGENCY_SHUTDOWN, ModeChangeReason::SAFETY_TRIGGERED);
        Serial.println("🚨 АВАРИЙНОЕ ОТКЛЮЧЕНИЕ: " + reason);
    }
    
    void resetFault() {
        if (current_mode == SystemMode::EMERGENCY_SHUTDOWN ||
            current_mode == SystemMode::FAULT) {
            consecutive_faults = 0;
            fault_count = 0;
            status_message = "Reset by user";
            transitionTo(SystemMode::OFF, ModeChangeReason::USER_COMMAND);
            Serial.println("🔄 Сброс аварии выполнен");
        }
    }
    
    // Проверки состояния
    bool isOperating() const {
        return (current_mode == SystemMode::HEATING ||
                current_mode == SystemMode::COOLING ||
                current_mode == SystemMode::DEFROSTING);
    }
    
    bool isHeating() const {
        return current_mode == SystemMode::HEATING;
    }
    
    bool isCooling() const {
        return current_mode == SystemMode::COOLING;
    }
    
    bool isFaulted() const {
        return (current_mode == SystemMode::FAULT ||
                current_mode == SystemMode::EMERGENCY_SHUTDOWN);
    }
    
    bool needsCompressor() const {
        return (current_mode == SystemMode::HEATING ||
                current_mode == SystemMode::COOLING);
    }
    
    bool shouldEnableHeating() const {
        return heating_mode && (current_mode == SystemMode::HEATING);
    }
    
    bool shouldEnableCooling() const {
        return cooling_mode && (current_mode == SystemMode::COOLING);
    }
    
    // Геттеры
    SystemMode getCurrentMode() const { return current_mode; }
    String getCurrentModeName() const { return getModeName(current_mode); }
    String getStatusMessage() const { return status_message; }
    int getFaultCount() const { return fault_count; }
    int getConsecutiveFaults() const { return consecutive_faults; }
    
    String getModeName(SystemMode mode) const {
        switch(mode) {
            case SystemMode::OFF: return "Off";
            case SystemMode::IDLE: return "Idle";
            case SystemMode::STARTING: return "Starting";
            case SystemMode::HEATING: return "Heating";
            case SystemMode::COOLING: return "Cooling";
            case SystemMode::VENTILATION: return "Ventilation";
            case SystemMode::DEFROSTING: return "Defrosting";
            case SystemMode::STANDBY: return "Standby";
            case SystemMode::STOPPING: return "Stopping";
            case SystemMode::FAULT: return "FAULT";
            case SystemMode::FAULT_RECOVERY: return "FaultRecovery";
            case SystemMode::EMERGENCY_SHUTDOWN: return "EMERGENCY";
            default: return "Unknown";
        }
    }
    
    String getReasonName(ModeChangeReason reason) const {
        switch(reason) {
            case ModeChangeReason::NONE: return "None";
            case ModeChangeReason::USER_COMMAND: return "UserCommand";
            case ModeChangeReason::TEMPERATURE: return "Temperature";
            case ModeChangeReason::SCHEDULE: return "Schedule";
            case ModeChangeReason::DEFROST_NEEDED: return "DefrostNeeded";
            case ModeChangeReason::SAFETY_TRIGGERED: return "SafetyTriggered";
            case ModeChangeReason::POWER_SAVE: return "PowerSave";
            case ModeChangeReason::TARGET_REACHED: return "TargetReached";
            case ModeChangeReason::EXTERNAL_CONDITION: return "ExternalCondition";
            default: return "Unknown";
        }
    }
    
    // История
    void printHistory() {
        if (history_count == 0) {
            Serial.println("История изменений режима пуста");
            return;
        }
        
        Serial.println("=== История последних " + String(history_count) + " изменений режима ===");
        for (int i = 0; i < history_count; i++) {
            ModeChange& c = history[i];
            Serial.println("  " + getModeName(c.from_mode) + " → " + 
                          getModeName(c.to_mode) + " (" + 
                          getReasonName(c.reason) + ")");
        }
    }
    
    // Статистика
    void printStatistics() {
        Serial.println("╔══════════════════════════════════════════╗");
        Serial.println("║       СТАТИСТИКА СИСТЕМЫ                 ║");
        Serial.println("╠══════════════════════════════════════════╣");
        Serial.println("  Режим: " + getCurrentModeName());
        Serial.println("  Температура: " + String(current_temperature, 1) + "°C " +
                      "(цель " + String(target_temperature, 1) + "°C)");
        Serial.println("  Всего аварий: " + String(fault_count));
        Serial.println("  Последовательных аварий: " + String(consecutive_faults));
        Serial.println("╠══════════════════════════════════════════╣");
        
        // Статистика по режимам
        const char* mode_names[] = {"Off", "Idle", "Starting", "Heating", "Cooling",
                                   "Ventilation", "Defrosting", "Standby", "Stopping",
                                   "Fault", "FaultRecovery", "Emergency"};
        
        for (int i = 0; i < 12; i++) {
            if (stats[i].enter_count > 0) {
                Serial.println("  " + String(mode_names[i]) + ": " +
                              String(stats[i].enter_count) + " раз, " +
                              String(stats[i].total_time / 60000) + " мин");
            }
        }
        
        Serial.println("╚══════════════════════════════════════════╝");
    }
    
    // MQTT публикация
    void publishToMQTT(const char* base_topic, 
                       void (*publish_func)(const char*, const char*)) {
        String base = String(base_topic) + "system/";
        
        publish_func((base + "mode").c_str(), getCurrentModeName().c_str());
        publish_func((base + "is_operating").c_str(), isOperating() ? "true" : "false");
        publish_func((base + "is_heating").c_str(), isHeating() ? "true" : "false");
        publish_func((base + "is_cooling").c_str(), isCooling() ? "true" : "false");
        publish_func((base + "is_faulted").c_str(), isFaulted() ? "true" : "false");
        publish_func((base + "fault_count").c_str(), String(fault_count).c_str());
        publish_func((base + "status").c_str(), status_message.c_str());
    }
};

#endif // SYSTEM_STATE_MACHINE_H
