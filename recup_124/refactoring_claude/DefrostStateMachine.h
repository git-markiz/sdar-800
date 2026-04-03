// DefrostStateMachine.h
// State Machine для управления циклом оттайки испарителя
#ifndef DEFROST_STATE_MACHINE_H
#define DEFROST_STATE_MACHINE_H

#include <Arduino.h>

// Состояния цикла оттайки
enum class DefrostState {
    IDLE,           // Нормальная работа, оттайка не нужна
    MONITORING,     // Подозрение на обмерзание, мониторинг
    PREPARING,      // Подготовка к оттайке (снижение нагрузки)
    REVERSING,      // Реверс 4-ходового клапана
    HEATING,        // Основной нагрев испарителя
    DRAINING,       // Дополнительный прогрев и слив конденсата
    COOLDOWN,       // Остывание перед возвратом в работу
    RETURNING       // Возврат к нормальной работе
};

class DefrostStateMachine {
private:
    DefrostState current_state;
    DefrostState previous_state;
    unsigned long state_start_time;
    unsigned long state_duration;
    
    // Накопитель обмерзания
    float frost_accumulator;
    unsigned long last_frost_update;
    
    // История оттаек
    struct DefrostCycle {
        unsigned long start_time;
        unsigned long duration;
        float frost_level;
        float T4_start;
        float T2_max;
        bool completed_successfully;
    };
    
    static const int HISTORY_SIZE = 10;
    DefrostCycle history[HISTORY_SIZE];
    int history_index;
    int history_count;
    
    // Текущий цикл оттайки
    unsigned long current_defrost_start;
    float defrost_start_T4;
    float defrost_max_T2;
    
    // Настройки (const для безопасности)
    static constexpr float FROST_THRESHOLD = 2400.0f;        // ~40 минут накопления
    static constexpr float T4_FREEZE_LIMIT = -0.5f;          // Порог обмерзания
    static constexpr float T4_FREEZE_URGENT = -5.0f;         // Срочная оттайка
    static constexpr float T2_DEFROST_TARGET = 15.0f;        // Целевая температура
    static constexpr unsigned long MAX_DEFROST_TIME = 600000; // 10 минут макс
    static constexpr unsigned long DRAIN_TIME = 180000;       // 3 минуты слив
    static constexpr float T2_COOLDOWN_TARGET = 10.0f;       // Остывание до 10°C
    static constexpr unsigned long PREPARE_TIME = 5000;       // 5 сек подготовка
    static constexpr unsigned long REVERSE_TIME = 5000;       // 5 сек реверс
    static constexpr unsigned long RETURN_TIME = 5000;        // 5 сек возврат
    
    // Статистика
    int total_defrost_cycles;
    unsigned long total_defrost_time;
    int emergency_defrosts;
    int successful_defrosts;
    int failed_defrosts;
    
    // Флаги
    bool forced_defrost;
    bool emergency_defrost;
    
public:
    DefrostStateMachine() {
        current_state = DefrostState::IDLE;
        previous_state = DefrostState::IDLE;
        state_start_time = 0;
        state_duration = 0;
        
        frost_accumulator = 0;
        last_frost_update = 0;
        
        history_index = 0;
        history_count = 0;
        
        current_defrost_start = 0;
        defrost_start_T4 = 0;
        defrost_max_T2 = -999;
        
        total_defrost_cycles = 0;
        total_defrost_time = 0;
        emergency_defrosts = 0;
        successful_defrosts = 0;
        failed_defrosts = 0;
        
        forced_defrost = false;
        emergency_defrost = false;
    }
    
    // Основной метод обновления (вызывать в loop каждые 5 сек)
    void update(float T4, float T2, float T0, bool compressor_running) {
        // Обновляем накопитель обмерзания
        updateFrostAccumulator(T4, T0, compressor_running);
        
        // Проверка срочной оттайки
        if (T4 < T4_FREEZE_URGENT && compressor_running && current_state == DefrostState::IDLE) {
            Serial.println("🚨 СРОЧНАЯ ОТТАЙКА! T4 = " + String(T4, 1) + "°C");
            forceDefrost(true);
        }
        
        // Обновляем длительность текущего состояния
        state_duration = millis() - state_start_time;
        
        // Машина состояний
        switch(current_state) {
            case DefrostState::IDLE:
                handleIdle();
                break;
                
            case DefrostState::MONITORING:
                handleMonitoring(T4);
                break;
                
            case DefrostState::PREPARING:
                handlePreparing();
                break;
                
            case DefrostState::REVERSING:
                handleReversing();
                break;
                
            case DefrostState::HEATING:
                handleHeating(T2);
                break;
                
            case DefrostState::DRAINING:
                handleDraining();
                break;
                
            case DefrostState::COOLDOWN:
                handleCooldown(T2);
                break;
                
            case DefrostState::RETURNING:
                handleReturning();
                break;
        }
        
        // Отслеживание максимальной температуры при оттайке
        if (isDefrosting() && T2 > defrost_max_T2) {
            defrost_max_T2 = T2;
        }
    }
    
private:
    // Обработчики состояний
    void handleIdle() {
        // Проверка условий запуска оттайки
        if (forced_defrost || frost_accumulator > FROST_THRESHOLD) {
            transitionTo(DefrostState::MONITORING);
        }
    }
    
    void handleMonitoring(float T4) {
        // Подтверждение необходимости оттайки
        if (forced_defrost || emergency_defrost) {
            // Принудительная - сразу готовимся
            transitionTo(DefrostState::PREPARING);
        }
        else if (T4 < T4_FREEZE_LIMIT && state_duration > 60000) {
            // Подтверждено обмерзание (1 минута)
            transitionTo(DefrostState::PREPARING);
        }
        else if (state_duration > 300000) {
            // Таймаут мониторинга (5 минут) - возврат
            Serial.println("⏱️ Таймаут мониторинга, возврат в IDLE");
            transitionTo(DefrostState::IDLE);
        }
    }
    
    void handlePreparing() {
        // Подготовка системы (снижение нагрузки, сохранение данных)
        if (state_duration > PREPARE_TIME) {
            // Начинаем цикл оттайки
            current_defrost_start = millis();
            defrost_start_T4 = -999; // Будет обновлено
            defrost_max_T2 = -999;
            
            if (emergency_defrost) {
                emergency_defrosts++;
            }
            
            transitionTo(DefrostState::REVERSING);
        }
    }
    
    void handleReversing() {
        // Реверс 4-ходового клапана (переключение на нагрев)
        if (state_duration > REVERSE_TIME) {
            transitionTo(DefrostState::HEATING);
        }
    }
    
    void handleHeating(float T2) {
        // Основной нагрев испарителя
        if (T2 > T2_DEFROST_TARGET) {
            // Достигнута целевая температура
            Serial.println("✅ Достигнута целевая T2 = " + String(T2, 1) + "°C");
            transitionTo(DefrostState::DRAINING);
        }
        else if (state_duration > MAX_DEFROST_TIME) {
            // Таймаут оттайки
            Serial.println("⏱️ Таймаут оттайки, T2 = " + String(T2, 1) + "°C");
            failed_defrosts++;
            transitionTo(DefrostState::DRAINING);
        }
    }
    
    void handleDraining() {
        // Дополнительный прогрев для полного слива конденсата
        if (state_duration > DRAIN_TIME) {
            transitionTo(DefrostState::COOLDOWN);
        }
    }
    
    void handleCooldown(float T2) {
        // Остывание перед возвратом в нормальный режим
        if (T2 < T2_COOLDOWN_TARGET) {
            transitionTo(DefrostState::RETURNING);
        }
        else if (state_duration > 120000) {
            // Таймаут остывания (2 минуты) - возвращаемся принудительно
            Serial.println("⏱️ Таймаут остывания, T2 = " + String(T2, 1) + "°C");
            transitionTo(DefrostState::RETURNING);
        }
    }
    
    void handleReturning() {
        // Возврат к нормальной работе (реверс клапана обратно)
        if (state_duration > RETURN_TIME) {
            // Завершаем цикл оттайки
            completeDefrostCycle();
            transitionTo(DefrostState::IDLE);
        }
    }
    
    // Переход между состояниями
    void transitionTo(DefrostState new_state) {
        previous_state = current_state;
        current_state = new_state;
        state_start_time = millis();
        state_duration = 0;
        
        Serial.println("🔄 Defrost: " + getStateName(previous_state) + 
                      " → " + getStateName(new_state));
    }
    
    // Обновление накопителя обмерзания
    void updateFrostAccumulator(float T4, float T0, bool compressor_running) {
        if (!compressor_running || current_state != DefrostState::IDLE) {
            last_frost_update = 0;
            return;
        }
        
        unsigned long now = millis();
        if (last_frost_update == 0) {
            last_frost_update = now;
            return;
        }
        
        float dt = (now - last_frost_update) / 1000.0f; // секунды
        last_frost_update = now;
        
        if (T4 < T4_FREEZE_LIMIT) {
            // Накопление мороза (чем холоднее T4, тем быстрее)
            float frost_rate = (T4_FREEZE_LIMIT - T4) / 10.0f;
            
            // Учет наружной температуры (чем холоднее, тем быстрее обмерзание)
            if (T0 < -10.0f) {
                frost_rate *= (1.0f + abs(T0) / 20.0f);
            }
            
            frost_accumulator += frost_rate * dt;
        } 
        else {
            // Естественное оттаивание
            float defrost_rate = (T4 - T4_FREEZE_LIMIT) / 5.0f;
            frost_accumulator -= defrost_rate * dt;
            frost_accumulator = max(0.0f, frost_accumulator);
        }
        
        // Ограничиваем накопитель
        frost_accumulator = constrain(frost_accumulator, 0.0f, 7200.0f); // Макс 2 часа
    }
    
    // Завершение цикла оттайки
    void completeDefrostCycle() {
        total_defrost_cycles++;
        total_defrost_time += (millis() - current_defrost_start);
        
        bool success = (defrost_max_T2 > T2_DEFROST_TARGET);
        if (success) {
            successful_defrosts++;
        }
        
        // Сохраняем в историю
        DefrostCycle cycle;
        cycle.start_time = current_defrost_start;
        cycle.duration = millis() - current_defrost_start;
        cycle.frost_level = frost_accumulator;
        cycle.T4_start = defrost_start_T4;
        cycle.T2_max = defrost_max_T2;
        cycle.completed_successfully = success;
        
        history[history_index] = cycle;
        history_index = (history_index + 1) % HISTORY_SIZE;
        if (history_count < HISTORY_SIZE) history_count++;
        
        // Сброс флагов и накопителя
        frost_accumulator = 0;
        forced_defrost = false;
        emergency_defrost = false;
        
        Serial.println("✅ Оттайка завершена: " + String(cycle.duration / 1000) + " сек, " +
                      "T2_max = " + String(defrost_max_T2, 1) + "°C, " +
                      (success ? "УСПЕШНО" : "ЧАСТИЧНО"));
    }
    
public:
    // Принудительная оттайка
    void forceDefrost(bool emergency = false) {
        if (current_state == DefrostState::IDLE) {
            forced_defrost = true;
            emergency_defrost = emergency;
            Serial.println("⚠️ Принудительная оттайка запущена" + 
                          String(emergency ? " (СРОЧНАЯ)" : ""));
        }
    }
    
    // Отмена оттайки (только на ранних стадиях)
    bool cancelDefrost() {
        if (current_state == DefrostState::MONITORING || 
            current_state == DefrostState::PREPARING) {
            Serial.println("🚫 Оттайка отменена");
            frost_accumulator *= 0.5f; // Частичный сброс
            forced_defrost = false;
            emergency_defrost = false;
            transitionTo(DefrostState::IDLE);
            return true;
        }
        return false;
    }
    
    // Геттеры для управления оборудованием
    bool isDefrosting() const {
        return current_state != DefrostState::IDLE;
    }
    
    bool shouldReverseValve() const {
        // 4-ходовой клапан в режиме реверса
        return (current_state >= DefrostState::REVERSING && 
                current_state <= DefrostState::COOLDOWN);
    }
    
    bool shouldEnableHeater() const {
        // ТЭН поддона включен при нагреве
        return (current_state == DefrostState::HEATING || 
                current_state == DefrostState::DRAINING);
    }
    
    bool shouldStopCompressor() const {
        // Компрессор работает только при реверсе, нагреве и сливе
        return (current_state != DefrostState::IDLE && 
                current_state != DefrostState::REVERSING &&
                current_state != DefrostState::HEATING &&
                current_state != DefrostState::DRAINING);
    }
    
    int getRecommendedFanSpeed() const {
        if (current_state == DefrostState::IDLE) return -1; // Не влияем
        if (current_state == DefrostState::HEATING || 
            current_state == DefrostState::DRAINING) return 30; // Минимум
        return 25; // Еще меньше
    }
    
    int getRecommendedCompressorHz() const {
        if (current_state == DefrostState::REVERSING ||
            current_state == DefrostState::HEATING ||
            current_state == DefrostState::DRAINING) {
            return 50; // Средние обороты для нагрева
        }
        return 0; // Остановка
    }
    
    // Информация о состоянии
    DefrostState getCurrentState() const { return current_state; }
    
    String getCurrentStateName() const {
        return getStateName(current_state);
    }
    
    String getStateName(DefrostState state) const {
        switch(state) {
            case DefrostState::IDLE: return "Idle";
            case DefrostState::MONITORING: return "Monitoring";
            case DefrostState::PREPARING: return "Preparing";
            case DefrostState::REVERSING: return "Reversing";
            case DefrostState::HEATING: return "Heating";
            case DefrostState::DRAINING: return "Draining";
            case DefrostState::COOLDOWN: return "Cooldown";
            case DefrostState::RETURNING: return "Returning";
            default: return "Unknown";
        }
    }
    
    unsigned long getStateDuration() const {
        return state_duration;
    }
    
    unsigned long getStateDurationSeconds() const {
        return state_duration / 1000;
    }
    
    // Информация о накопителе обмерзания
    float getFrostAccumulator() const {
        return frost_accumulator;
    }
    
    float getFrostPercent() const {
        return (frost_accumulator / FROST_THRESHOLD) * 100.0f;
    }
    
    unsigned long getEstimatedTimeToDefrost() const {
        if (frost_accumulator >= FROST_THRESHOLD) return 0;
        float remaining = FROST_THRESHOLD - frost_accumulator;
        // Предполагаем средний темп накопления 1 сек = 1 единица
        return (unsigned long)remaining;
    }
    
    // Статистика
    int getTotalCycles() const { return total_defrost_cycles; }
    int getSuccessfulCycles() const { return successful_defrosts; }
    int getFailedCycles() const { return failed_defrosts; }
    int getEmergencyCycles() const { return emergency_defrosts; }
    
    unsigned long getTotalDefrostTime() const {
        return total_defrost_time;
    }
    
    unsigned long getAverageDefrostTime() const {
        if (total_defrost_cycles == 0) return 0;
        return total_defrost_time / total_defrost_cycles;
    }
    
    // История последних оттаек
    void printHistory() {
        if (history_count == 0) {
            Serial.println("История оттаек пуста");
            return;
        }
        
        Serial.println("=== История последних " + String(history_count) + " оттаек ===");
        for (int i = 0; i < history_count; i++) {
            DefrostCycle& c = history[i];
            Serial.println("  #" + String(i + 1) + ": " + 
                          String(c.duration / 1000) + "сек, " +
                          "T2=" + String(c.T2_max, 1) + "°C, " +
                          (c.completed_successfully ? "✅" : "⚠️"));
        }
    }
    
    // Детальная статистика
    void printStatistics() {
        Serial.println("╔══════════════════════════════════════════╗");
        Serial.println("║        СТАТИСТИКА ОТТАЙКИ                ║");
        Serial.println("╠══════════════════════════════════════════╣");
        Serial.println("  Текущее состояние: " + getCurrentStateName());
        Serial.println("  Длительность: " + String(getStateDurationSeconds()) + " сек");
        Serial.println("  Обмерзание: " + String(getFrostPercent(), 0) + "%");
        
        if (getFrostPercent() < 100) {
            Serial.println("  До оттайки: ~" + String(getEstimatedTimeToDefrost() / 60) + " мин");
        }
        
        Serial.println("╠══════════════════════════════════════════╣");
        Serial.println("  Всего циклов: " + String(total_defrost_cycles));
        Serial.println("  Успешных: " + String(successful_defrosts));
        Serial.println("  Частичных: " + String(failed_defrosts));
        Serial.println("  Срочных: " + String(emergency_defrosts));
        
        if (total_defrost_cycles > 0) {
            Serial.println("  Средняя длительность: " + 
                          String(getAverageDefrostTime() / 1000) + " сек");
            Serial.println("  Общее время: " + 
                          String(total_defrost_time / 60000) + " мин");
        }
        
        Serial.println("╚══════════════════════════════════════════╝");
    }
    
    // MQTT публикация
    void publishToMQTT(const char* base_topic, 
                       void (*publish_func)(const char*, const char*)) {
        String base = String(base_topic) + "defrost/";
        
        publish_func((base + "state").c_str(), getCurrentStateName().c_str());
        publish_func((base + "is_active").c_str(), isDefrosting() ? "true" : "false");
        publish_func((base + "frost_percent").c_str(), String(getFrostPercent(), 0).c_str());
        publish_func((base + "state_duration").c_str(), String(getStateDurationSeconds()).c_str());
        publish_func((base + "total_cycles").c_str(), String(total_defrost_cycles).c_str());
        publish_func((base + "successful_cycles").c_str(), String(successful_defrosts).c_str());
        publish_func((base + "avg_duration").c_str(), String(getAverageDefrostTime() / 1000).c_str());
    }
};

#endif // DEFROST_STATE_MACHINE_H
