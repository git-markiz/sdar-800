// EEVCoordinator.h
// Координатор EEV с остальными State Machines системы
// Обеспечивает безопасную работу EEV в координации с компрессором, оттайкой и системой
#ifndef EEV_COORDINATOR_H
#define EEV_COORDINATOR_H

#include "eev_controller.h"
#include "SystemStateMachine.h"
#include "CompressorStateMachine.h"
#include "DefrostStateMachine.h"

class EEVCoordinator {
private:
    EEVController& eev;
    SystemStateMachine& systemSM;
    CompressorStateMachine& compressorSM;
    DefrostStateMachine& defrostSM;
    
    // Специальные позиции EEV для разных режимов
    struct EEVPositions {
        int defrost_preparing;      // Подготовка к оттайке
        int defrost_active;         // Во время оттайки
        int defrost_returning;      // Возврат после оттайки
        int prestart;               // Перед запуском компрессора
        int emergency_closed;       // При аварии (закрыт)
        int emergency_open;         // При перегреве конденсатора (открыт)
        int idle;                   // В режиме ожидания
    } positions;
    
    // Ограничения скорости изменения
    struct RateLimits {
        int max_opening_rate;       // Макс скорость открытия (шагов/обновление)
        int max_closing_rate;       // Макс скорость закрытия (шагов/обновление)
        int startup_opening_rate;   // При запуске
        int shutdown_closing_rate;  // При остановке
    } rate_limits;
    
    // Последняя позиция (для ограничения скорости)
    int last_eev_position;
    unsigned long last_update_time;
    
    // Статистика и флаги
    int override_count;             // Сколько раз переопределили решение EEV
    bool last_was_override;
    String last_override_reason;
    
    // Задержки и таймеры
    unsigned long compressor_stop_time;
    unsigned long defrost_end_time;
    static constexpr unsigned long STABILIZATION_DELAY = 30000; // 30 сек после остановки
    
public:
    EEVCoordinator(EEVController& eev_ctrl,
                   SystemStateMachine& sys_sm,
                   CompressorStateMachine& comp_sm,
                   DefrostStateMachine& def_sm)
        : eev(eev_ctrl), systemSM(sys_sm), compressorSM(comp_sm), defrostSM(def_sm) {
        
        // Инициализация позиций
        positions.defrost_preparing = 120;
        positions.defrost_active = 100;
        positions.defrost_returning = 80;
        positions.prestart = 70;
        positions.emergency_closed = 300;
        positions.emergency_open = 50;
        positions.idle = 80;
        
        // Инициализация ограничений скорости
        rate_limits.max_opening_rate = 10;      // Макс 10 шагов за раз открытия
        rate_limits.max_closing_rate = 5;       // Макс 5 шагов за раз закрытия
        rate_limits.startup_opening_rate = 5;   // При запуске медленно
        rate_limits.shutdown_closing_rate = 10; // При остановке можно быстрее
        
        last_eev_position = positions.idle;
        last_update_time = 0;
        
        override_count = 0;
        last_was_override = false;
        last_override_reason = "";
        
        compressor_stop_time = 0;
        defrost_end_time = 0;
    }
    
    // ========================================================================
    // ОСНОВНОЙ МЕТОД КООРДИНАЦИИ
    // ========================================================================
    
    void update(const SensorData& sensors, ControlOutput& output) {
        last_update_time = millis();
        
        // ПРИОРИТЕТ 1: КРИТИЧЕСКИЕ АВАРИИ
        if (checkCriticalFaults(sensors, output)) {
            applyOverride("Critical fault", output);
            return;
        }
        
        // ПРИОРИТЕТ 2: ОТТАЙКА
        if (defrostSM.isDefrosting()) {
            handleDefrostMode(sensors, output);
            applyOverride("Defrost mode", output);
            return;
        }
        
        // ПРИОРИТЕТ 3: АВАРИИ КОМПРЕССОРА
        if (compressorSM.isFaulted()) {
            handleCompressorFault(sensors, output);
            applyOverride("Compressor fault", output);
            return;
        }
        
        // ПРИОРИТЕТ 4: ПЕРЕХОДНЫЕ РЕЖИМЫ КОМПРЕССОРА
        if (isCompressorTransient()) {
            handleCompressorTransient(sensors, output);
            applyOverride("Compressor transient", output);
            return;
        }
        
        // ПРИОРИТЕТ 5: СИСТЕМА ВЫКЛЮЧЕНА
        if (!systemSM.isOperating()) {
            handleSystemOff(sensors, output);
            applyOverride("System off", output);
            return;
        }
        
        // НОРМАЛЬНЫЙ РЕЖИМ: передаем управление EEVController
        eev.update(sensors, output);
        
        // Применяем ограничения скорости изменения
        applyRateLimits(output);
        
        // Применяем дополнительные ограничения от системы
        applySystemConstraints(sensors, output);
        
        // Сбрасываем флаг override
        last_was_override = false;
    }
    
private:
    // ========================================================================
    // ОБРАБОТЧИКИ СПЕЦИАЛЬНЫХ РЕЖИМОВ
    // ========================================================================
    
    // Проверка критических аварий
    bool checkCriticalFaults(const SensorData& sensors, ControlOutput& output) {
        // 1. Перегрев конденсатора
        if (sensors.condenser_temp > 75.0f) {
            output.eev_position = positions.emergency_open;
            output.status_message = "CRITICAL: Condenser overheat - EEV emergency open";
            output.safety_triggered = true;
            
            Serial.println("🚨 КРИТИЧНО: Перегрев конденсатора " + 
                          String(sensors.condenser_temp, 1) + "°C");
            return true;
        }
        
        // 2. Замерзание испарителя
        if (sensors.evaporator_out < -10.0f && sensors.compressor_running) {
            output.eev_position = positions.emergency_closed;
            output.status_message = "CRITICAL: Evaporator freezing - EEV emergency closed";
            output.safety_triggered = true;
            
            Serial.println("🚨 КРИТИЧНО: Замерзание испарителя " + 
                          String(sensors.evaporator_out, 1) + "°C");
            return true;
        }
        
        return false;
    }
    
    // Режим оттайки
    void handleDefrostMode(const SensorData& sensors, ControlOutput& output) {
        DefrostState defrost_state = defrostSM.getCurrentState();
        
        switch(defrost_state) {
            case DefrostState::MONITORING:
                // Мониторинг - нормальная работа EEV
                eev.update(sensors, output);
                break;
                
            case DefrostState::PREPARING:
                // Подготовка - начинаем закрывать EEV
                output.eev_position = positions.defrost_preparing;
                output.eev_correction = 0;
                output.status_message = "Defrost preparing - closing EEV";
                output.state = SystemState::IDLE;
                
                Serial.println("❄️ Подготовка к оттайке - EEV " + 
                              String(positions.defrost_preparing));
                break;
                
            case DefrostState::REVERSING:
                // Реверс клапана - фиксированная позиция
                output.eev_position = positions.defrost_active;
                output.eev_correction = 0;
                output.status_message = "Defrost reversing - EEV fixed position";
                output.state = SystemState::IDLE;
                
                // Переводим EEV в IDLE
                eev.forceState(SystemState::IDLE);
                break;
                
            case DefrostState::HEATING:
            case DefrostState::DRAINING:
                // Активная оттайка - держим фиксированную позицию
                output.eev_position = positions.defrost_active;
                output.eev_correction = 0;
                output.status_message = "Defrost active - EEV position " + 
                                       String(positions.defrost_active);
                output.state = SystemState::IDLE;
                break;
                
            case DefrostState::COOLDOWN:
                // Остывание - начинаем открывать
                output.eev_position = positions.defrost_returning;
                output.eev_correction = 0;
                output.status_message = "Defrost cooldown - opening EEV";
                output.state = SystemState::IDLE;
                break;
                
            case DefrostState::RETURNING:
                // Возврат - готовимся к нормальной работе
                output.eev_position = positions.prestart;
                output.eev_correction = 0;
                output.status_message = "Defrost returning - EEV to prestart";
                output.state = SystemState::STARTUP;
                
                // Сбрасываем EEV в режим запуска
                eev.resetToIdle();
                
                defrost_end_time = millis();
                
                Serial.println("✅ Возврат после оттайки - EEV сброшен");
                break;
                
            default:
                eev.update(sensors, output);
                break;
        }
    }
    
    // Авария компрессора
    void handleCompressorFault(const SensorData& sensors, ControlOutput& output) {
        output.eev_position = positions.emergency_closed;
        output.eev_correction = 0;
        output.status_message = "Compressor fault - EEV emergency closed";
        output.state = SystemState::FAULT;
        output.safety_triggered = true;
        
        // Переводим EEV в FAULT
        eev.forceState(SystemState::FAULT);
        
        compressor_stop_time = millis();
        
        Serial.println("🚨 Авария компрессора - EEV закрыт в позицию " + 
                      String(positions.emergency_closed));
    }
    
    // Проверка переходного режима компрессора
    bool isCompressorTransient() {
        CompressorState comp_state = compressorSM.getCurrentState();
        
        return (comp_state == CompressorState::PRESTART_CHECK ||
                comp_state == CompressorState::OIL_HEATING ||
                comp_state == CompressorState::STARTING ||
                comp_state == CompressorState::DECELERATING ||
                comp_state == CompressorState::STOPPING ||
                comp_state == CompressorState::COOLDOWN);
    }
    
    // Обработка переходных режимов компрессора
    void handleCompressorTransient(const SensorData& sensors, ControlOutput& output) {
        CompressorState comp_state = compressorSM.getCurrentState();
        
        switch(comp_state) {
            case CompressorState::PRESTART_CHECK:
                // Предстартовая проверка - устанавливаем начальную позицию
                output.eev_position = positions.prestart;
                output.eev_correction = 0;
                output.status_message = "Compressor prestart - EEV preset to " + 
                                       String(positions.prestart);
                output.state = SystemState::IDLE;
                
                // Переводим EEV в режим ожидания
                eev.resetToIdle();
                
                Serial.println("🔧 Предстартовая проверка - EEV в позицию " + 
                              String(positions.prestart));
                break;
                
            case CompressorState::OIL_HEATING:
                // Прогрев масла - держим начальную позицию
                output.eev_position = positions.prestart;
                output.eev_correction = 0;
                output.status_message = "Oil heating - EEV waiting";
                output.state = SystemState::IDLE;
                break;
                
            case CompressorState::STARTING:
            case CompressorState::ACCELERATING:
                // Запуск - используем таблицу запуска EEV
                eev.update(sensors, output);
                
                // Но ограничиваем скорость открытия
                if (output.eev_correction > rate_limits.startup_opening_rate) {
                    output.eev_correction = rate_limits.startup_opening_rate;
                    output.status_message += " (rate limited)";
                }
                
                Serial.println("🚀 Запуск компрессора - EEV коррекция " + 
                              String(output.eev_correction));
                break;
                
            case CompressorState::DECELERATING:
            case CompressorState::STOPPING:
                // Остановка - плавно закрываем EEV
                int target_position = max(positions.prestart, 
                                         eev.getCurrentEEVPosition() - 
                                         rate_limits.shutdown_closing_rate);
                
                output.eev_position = target_position;
                output.eev_correction = 0;
                output.status_message = "Compressor stopping - closing EEV to " + 
                                       String(target_position);
                output.state = SystemState::IDLE;
                
                compressor_stop_time = millis();
                break;
                
            case CompressorState::COOLDOWN:
                // Остывание - закрытая позиция
                output.eev_position = positions.idle;
                output.eev_correction = 0;
                output.status_message = "Compressor cooldown - EEV idle";
                output.state = SystemState::IDLE;
                
                // Переводим EEV в IDLE
                eev.forceState(SystemState::IDLE);
                break;
                
            default:
                eev.update(sensors, output);
                break;
        }
    }
    
    // Система выключена
    void handleSystemOff(const SensorData& sensors, ControlOutput& output) {
        output.eev_position = positions.idle;
        output.eev_correction = 0;
        output.status_message = "System off - EEV idle position";
        output.state = SystemState::IDLE;
        
        // Переводим EEV в IDLE
        eev.forceState(SystemState::IDLE);
    }
    
    // ========================================================================
    // ОГРАНИЧЕНИЯ И ПРОВЕРКИ
    // ========================================================================
    
    // Применение ограничений скорости изменения
    void applyRateLimits(ControlOutput& output) {
        int current_position = eev.getCurrentEEVPosition();
        int target_position = output.eev_position;
        
        if (output.eev_correction != 0) {
            // Если есть коррекция - применяем её к текущей позиции
            target_position = current_position + output.eev_correction;
        }
        
        int delta = target_position - current_position;
        
        // Определяем лимит скорости
        int max_delta;
        if (delta > 0) {
            // Открытие
            max_delta = rate_limits.max_opening_rate;
        } else {
            // Закрытие
            max_delta = rate_limits.max_closing_rate;
        }
        
        // Ограничиваем изменение
        if (abs(delta) > max_delta) {
            int limited_delta = (delta > 0) ? max_delta : -max_delta;
            output.eev_position = current_position + limited_delta;
            output.eev_correction = limited_delta;
            
            // Serial.println("⚠️ Ограничена скорость EEV: " + 
            //               String(delta) + " → " + String(limited_delta));
        }
        
        last_eev_position = output.eev_position;
    }
    
    // Применение дополнительных ограничений от системы
    void applySystemConstraints(const SensorData& sensors, ControlOutput& output) {
        // 1. Ограничение при низких оборотах компрессора
        if (sensors.compressor_rpm < 30 && sensors.compressor_running) {
            // Низкие обороты - не открываем слишком сильно
            if (output.eev_position < 100) {
                output.eev_position = max(output.eev_position, 100);
                output.status_message += " (low RPM limit)";
            }
        }
        
        // 2. Ограничение по температуре конденсатора
        if (sensors.condenser_temp > 65.0f) {
            // Высокая температура конденсатора - слегка открываем
            if (output.eev_correction > 0) {
                output.eev_correction = min(output.eev_correction, 2);
            }
            output.status_message += " (condenser temp limit)";
        }
        
        // 3. Ограничение после недавней остановки
        if (compressor_stop_time > 0 && 
            (millis() - compressor_stop_time) < STABILIZATION_DELAY) {
            // Недавно остановились - не разрешаем большие изменения
            if (abs(output.eev_correction) > 3) {
                output.eev_correction = (output.eev_correction > 0) ? 3 : -3;
                output.status_message += " (post-stop limit)";
            }
        }
        
        // 4. Ограничение после оттайки
        if (defrost_end_time > 0 && 
            (millis() - defrost_end_time) < STABILIZATION_DELAY) {
            // Недавно закончилась оттайка - осторожно
            if (abs(output.eev_correction) > 5) {
                output.eev_correction = (output.eev_correction > 0) ? 5 : -5;
                output.status_message += " (post-defrost limit)";
            }
        }
    }
    
    // Отметка переопределения решения EEV
    void applyOverride(String reason, ControlOutput& output) {
        if (!last_was_override) {
            override_count++;
            last_was_override = true;
            last_override_reason = reason;
            
            // Serial.println("🔄 EEV переопределен: " + reason);
        }
    }
    
public:
    // ========================================================================
    // ПРОВЕРКИ И РЕКОМЕНДАЦИИ
    // ========================================================================
    
    // Можно ли менять обороты компрессора
    bool canChangeCompressorSpeed(const SensorData& sensors) {
        // Не разрешаем при переопределении EEV
        if (last_was_override) {
            return false;
        }
        
        // Не разрешаем при адаптации EEV
        if (eev.getState() == SystemState::ADAPTING) {
            return false;
        }
        
        // Не разрешаем при большой ошибке SH
        float current_sh = eev.getCurrentSuperheat(sensors);
        float target_sh = eev.getAdaptiveTargetSH();
        
        if (abs(current_sh - target_sh) > 3.0f) {
            return false;
        }
        
        // Не разрешаем при быстром изменении SH
        float sh_rate = eev.getCurrentTrendSlope();
        if (abs(sh_rate) > 1.5f) {  // Более 1.5°C/мин
            return false;
        }
        
        // Не разрешаем сразу после переопределения
        if (override_count > 0 && (millis() - last_update_time) < 10000) {
            return false;
        }
        
        return true;
    }
    
    // Рекомендация по оборотам компрессора
    int getRecommendedCompressorHz(const SensorData& sensors) {
        // Возвращаем рекомендацию от EEV контроллера
        return eev.isCompressorAllowedToChange(sensors) ? 
               -1 :  // -1 = можно менять свободно
               sensors.compressor_rpm; // Держать текущие обороты
    }
    
    // Нужно ли срочно остановить компрессор
    bool needsEmergencyStop(const SensorData& sensors) {
        // Критический перегрев конденсатора
        if (sensors.condenser_temp > 80.0f) {
            return true;
        }
        
        // Критическое замерзание
        if (sensors.evaporator_out < -15.0f) {
            return true;
        }
        
        return false;
    }
    
    // ========================================================================
    // НАСТРОЙКИ
    // ========================================================================
    
    // Установка специальных позиций
    void setDefrostPositions(int preparing, int active, int returning) {
        positions.defrost_preparing = preparing;
        positions.defrost_active = active;
        positions.defrost_returning = returning;
    }
    
    void setEmergencyPositions(int closed, int open) {
        positions.emergency_closed = closed;
        positions.emergency_open = open;
    }
    
    void setIdlePosition(int idle) {
        positions.idle = idle;
    }
    
    void setPrestartPosition(int prestart) {
        positions.prestart = prestart;
    }
    
    // Установка ограничений скорости
    void setRateLimits(int opening, int closing, int startup, int shutdown) {
        rate_limits.max_opening_rate = opening;
        rate_limits.max_closing_rate = closing;
        rate_limits.startup_opening_rate = startup;
        rate_limits.shutdown_closing_rate = shutdown;
    }
    
    // ========================================================================
    // ДИАГНОСТИКА И СТАТИСТИКА
    // ========================================================================
    
    void printStatus() {
        Serial.println("╔══════════════════════════════════════════╗");
        Serial.println("║       EEV КООРДИНАТОР                    ║");
        Serial.println("╠══════════════════════════════════════════╣");
        
        // Состояние EEV
        Serial.println("  EEV состояние: " + getEEVStateName());
        Serial.println("  EEV позиция: " + String(eev.getCurrentEEVPosition()) + " шагов");
        Serial.println("  Адаптивная SH: " + String(eev.getAdaptiveTargetSH(), 1) + "°C");
        
        // Тренд
        float slope = eev.getCurrentTrendSlope();
        String trend_str = (slope > 0) ? "↗ +" : "↘ ";
        Serial.println("  Тренд SH: " + trend_str + String(abs(slope), 2) + "°C/мин");
        
        Serial.println("╠══════════════════════════════════════════╣");
        
        // Координация
        if (last_was_override) {
            Serial.println("  🔄 Переопределено: " + last_override_reason);
        }
        
        if (defrostSM.isDefrosting()) {
            Serial.println("  ❄️ ОТТАЙКА: " + defrostSM.getCurrentStateName());
        }
        
        if (compressorSM.isFaulted()) {
            Serial.println("  🚨 АВАРИЯ компрессора");
        }
        
        if (isCompressorTransient()) {
            Serial.println("  🔧 Переходный режим: " + 
                          getCompressorStateName());
        }
        
        Serial.println("╠══════════════════════════════════════════╣");
        
        // Проверки
        SensorData dummy;
        if (!canChangeCompressorSpeed(dummy)) {
            Serial.println("  ⏸️ Изменение компрессора ЗАПРЕЩЕНО");
        } else {
            Serial.println("  ✅ Изменение компрессора разрешено");
        }
        
        Serial.println("  Переопределений: " + String(override_count));
        
        Serial.println("╚══════════════════════════════════════════╝");
    }
    
    void printDetailedStatus(const SensorData& sensors) {
        printStatus();
        
        Serial.println("");
        Serial.println("═══ Детальная информация ═══");
        Serial.println("  Компрессор: " + String(sensors.compressor_rpm) + " Гц " +
                      (sensors.compressor_running ? "работает" : "остановлен"));
        Serial.println("  Система: " + systemSM.getCurrentModeName());
        Serial.println("  Оттайка: " + defrostSM.getCurrentStateName() + 
                      " (" + String(defrostSM.getFrostPercent(), 0) + "%)");
        
        Serial.println("");
        Serial.println("  T2: " + String(sensors.evaporator_out, 1) + "°C");
        Serial.println("  T4: " + String(sensors.refrigerant_out, 1) + "°C");
        Serial.println("  T8: " + String(sensors.condenser_temp, 1) + "°C");
        Serial.println("  SH текущий: " + String(eev.getCurrentSuperheat(sensors), 1) + "°C");
        Serial.println("  SH целевой: " + String(eev.getAdaptiveTargetSH(), 1) + "°C");
        Serial.println("═══════════════════════════════");
    }
    
    // Геттеры для статистики
    int getOverrideCount() const { return override_count; }
    bool isLastOverride() const { return last_was_override; }
    String getLastOverrideReason() const { return last_override_reason; }
    
    // Сброс статистики
    void resetStatistics() {
        override_count = 0;
        last_was_override = false;
        last_override_reason = "";
    }
    
private:
    // Вспомогательные методы для вывода
    String getEEVStateName() {
        switch(eev.getState()) {
            case SystemState::IDLE: return "Idle";
            case SystemState::STARTUP: return "Startup";
            case SystemState::STABILIZING: return "Stabilizing";
            case SystemState::RUNNING: return "Running";
            case SystemState::FAULT: return "FAULT";
            case SystemState::SAFETY_HOLD: return "SafetyHold";
            case SystemState::ADAPTING: return "Adapting";
            default: return "Unknown";
        }
    }
    
    String getCompressorStateName() {
        switch(compressorSM.getCurrentState()) {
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
};

#endif // EEV_COORDINATOR_H
