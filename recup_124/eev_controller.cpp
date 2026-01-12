// eev_controller.cpp - Реализация инкапсулированного контроллера EEV
#include "eev_controller.h"

// Таблица безопасного запуска
const EEVController::StartupPoint EEVController::startup_table[6] = {
    {0,   12.0, 190},
    {30,  10.3, 170},
    {60,  8.7,  130},
    {120, 7.8,  100},
    {180, 7.4,  80},
    {240, 7.0,  70}
};

// Конструктор
EEVController::EEVController() {
    current_state = SystemState::IDLE;
    current_eev_position = 250; // Начальная позиция в idle
    state_start_time = millis();
    system_start_time = millis();
    last_correction_time = 0;
    
    // Конфигурация по умолчанию
    config.target_superheat = 8.0f;
    config.condenser_limit = 55.0f;
    config.freeze_protection = 2.0f;
    config.eev_min = 50;
    config.eev_max = 400;
    config.eev_max_step = 10;
    config.compressor_delay = 15;
    config.idle_eev_position = 250; // EEV наполовину открыт в idle
    
    // PID параметры по умолчанию
    pid_superheat.kp = 2.0f;
    pid_superheat.ki = 0.05f;
    pid_superheat.kd = 0.5f;
    pid_superheat.integral = 0.0f;
    pid_superheat.last_error = 0.0f;
    pid_superheat.last_update = millis();
    
    pid_condenser.kp = 1.0f;
    pid_condenser.ki = 0.02f;
    pid_condenser.kd = 0.3f;
    pid_condenser.integral = 0.0f;
    pid_condenser.last_error = 0.0f;
    pid_condenser.last_update = millis();
}

// Инициализация
void EEVController::initialize() {
    current_state = SystemState::IDLE;
    state_start_time = millis();
    system_start_time = millis();
    current_eev_position = config.idle_eev_position;
    
    // Сброс интегралов PID
    pid_superheat.integral = 0.0f;
    pid_condenser.integral = 0.0f;
    
    Serial.println("✅ EEVController: Инициализирован в состоянии IDLE");
}

// Основной метод обновления
void EEVController::update(const SensorData& sensors, ControlOutput& output) {
    // Сбрасываем выходные данные
    output = ControlOutput{
        .eev_position = current_eev_position,
        .eev_correction = 0,
        .compressor_speed = sensors.compressor_rpm,
        .target_sh = config.target_superheat,
        .state = current_state,
        .status_message = "",
        .safety_triggered = false
    };
    
    // Проверка условий для перехода в IDLE
    if (shouldTransitionToIdle(sensors) && current_state != SystemState::IDLE) {
        current_state = SystemState::IDLE;
        state_start_time = millis();
        output.status_message = "Переход в режим ожидания (IDLE)";
    }
    
    // Проверка безопасности (высший приоритет)
    if (checkSafety(sensors, output)) {
        output.safety_triggered = true;
        handleSafety(sensors, output);
        return;
    }
    
    // Обработка по текущему состоянию
    switch (current_state) {
        case SystemState::IDLE:
            handleIdle(sensors, output);
            break;
            
        case SystemState::STARTUP:
            handleStartup(sensors, output);
            break;
            
        case SystemState::STABILIZING:
        case SystemState::RUNNING:
            handleRunning(sensors, output);
            break;
            
        case SystemState::FAULT:
        case SystemState::SAFETY_HOLD:
            // В аварийных состояниях не делаем коррекций
            output.eev_correction = 0;
            output.status_message = "Система в аварийном режиме";
            break;
    }
    
    // Обновляем позицию EEV
    if (output.eev_correction != 0) {
        current_eev_position += output.eev_correction;
        current_eev_position = constrain(current_eev_position, 
                                        config.eev_min, config.eev_max);
        output.eev_position = current_eev_position;
        last_correction_time = millis();
    }
}

// Проверка условий для перехода в IDLE
bool EEVController::shouldTransitionToIdle(const SensorData& sensors) {
    // Условия для перехода в IDLE:
    // 1. Система выключена
    if (!sensors.system_enabled) {
        return true;
    }
    
    // 2. Компрессор не работает
    if (!sensors.compressor_running || sensors.compressor_rpm <= 0) {
        return true;
    }
    
    // 3. Режим оттайки (если есть такой флаг)
    // if (sensors.defrost_mode) {
    //     return true;
    // }
    
    return false;
}

// Обработка режима ожидания (IDLE)
void EEVController::handleIdle(const SensorData& sensors, ControlOutput& output) {
    // В режиме ожидания двигаем EEV к позиции ожидания
    if (current_eev_position != config.idle_eev_position) {
        moveToIdlePosition(output);
        return;
    }
    
    // Проверка условий для выхода из IDLE
    if (sensors.system_enabled && 
        sensors.compressor_running && 
        sensors.compressor_rpm > 0) {
        
        // Переход к запуску
        current_state = SystemState::STARTUP;
        state_start_time = millis();
        system_start_time = millis();
        output.status_message = "Запуск системы...";
        
        // Сброс интегралов PID при старте
        pid_superheat.integral = 0.0f;
        pid_condenser.integral = 0.0f;
    } else {
        output.status_message = "Ожидание (компрессор выключен)";
    }
}

// Перемещение EEV в позицию ожидания
void EEVController::moveToIdlePosition(ControlOutput& output) {
    int correction = config.idle_eev_position - current_eev_position;
    
    // Плавное перемещение
    if (abs(correction) > 5) {
        correction = constrain(correction, -20, 20);
        output.eev_correction = correction;
        output.status_message = "IDLE: EEV → " + String(config.idle_eev_position);
    } else {
        // Если почти на месте - устанавливаем точно
        output.eev_correction = correction;
    }
}

// Обработка фазы запуска (обновленная)
void EEVController::handleStartup(const SensorData& sensors, ControlOutput& output) {
    // Проверка, не вернулись ли мы в IDLE
    if (shouldTransitionToIdle(sensors)) {
        current_state = SystemState::IDLE;
        output.status_message = "Прерван запуск - переход в IDLE";
        return;
    }
    
    unsigned long runtime = (millis() - system_start_time) / 1000;
    
    // Находим текущую точку в таблице
    const StartupPoint* point = &startup_table[0];
    for (int i = 0; i < 6; i++) {
        if (runtime >= startup_table[i].time_sec) {
            point = &startup_table[i];
        }
    }
    
    // Устанавливаем целевую SH
    output.target_sh = point->target_sh;
    
    // Рассчитываем коррекцию EEV
    int target_eev = point->eev_position;
    int correction = target_eev - current_eev_position;
    
    // Плавная коррекция
    if (abs(correction) > 5) {
        correction = constrain(correction, -10, 10);
        output.eev_correction = correction;
        
        output.status_message = "Запуск: EEV→" + String(target_eev) + 
                               ", SH→" + String(point->target_sh, 1) + "°C";
    }
    
    // Переход к стабилизации через 5 минут
    if (runtime > 300 && sensors.compressor_rpm > 0) {
        current_state = SystemState::STABILIZING;
        state_start_time = millis();
        output.status_message = "✅ Запуск завершен, переход к стабилизации";
    }
}

// Обработка рабочего режима (обновленная)
void EEVController::handleRunning(const SensorData& sensors, ControlOutput& output) {
    // Проверка, не вернулись ли мы в IDLE
    if (shouldTransitionToIdle(sensors)) {
        current_state = SystemState::IDLE;
        output.status_message = "Переход в IDLE (компрессор остановлен)";
        return;
    }
    
    // Проверяем время с последней коррекции
    if (millis() - last_correction_time < 1000) {
        return; // Минимальный интервал 1 секунда
    }
    
    // Если в состоянии стабилизации - ждем 30 секунд
    if (current_state == SystemState::STABILIZING) {
        if (millis() - state_start_time > 30000) {
            current_state = SystemState::RUNNING;
            output.status_message = "✅ Система стабилизирована, переход к PID";
        } else {
            output.status_message = "Стабилизация...";
            return;
        }
    }
    
    // Применяем PID регулирование
    applyPID(sensors, output);
}

// Проверка безопасности (без изменений)
bool EEVController::checkSafety(const SensorData& sensors, ControlOutput& output) {
    float current_sh = sensors.evaporator_out - sensors.refrigerant_out;
    
    // 1. Опасная температура конденсатора
    if (sensors.condenser_temp >= config.condenser_limit) {
        output.status_message = "⚠️ Опасная Tконд: " + 
                               String(sensors.condenser_temp, 1) + "°C";
        return true;
    }
    
    // 2. Опасный низкий суперперегрев
    if (current_sh <= config.freeze_protection) {
        output.status_message = "⚠️ Низкий SH: " + String(current_sh, 1) + "°C";
        return true;
    }
    
    // 3. Замерзание испарителя
    if (sensors.refrigerant_out <= config.freeze_protection) {
        output.status_message = "⚠️ Замерзание испарителя";
        return true;
    }
    
    return false;
}

// Обработка аварийной ситуации (обновленная)
void EEVController::handleSafety(const SensorData& sensors, ControlOutput& output) {
    // В аварийной ситуации закрываем EEV
    int safety_correction = 30;
    
    // Проверяем границы
    int new_pos = current_eev_position + safety_correction;
    if (new_pos <= config.eev_max) {
        output.eev_correction = safety_correction;
    } else {
        output.eev_correction = config.eev_max - current_eev_position;
    }
    
    // Переходим в состояние безопасности
    current_state = SystemState::SAFETY_HOLD;
    state_start_time = millis();
    
    Serial.println("🚨 " + output.status_message + " - EEV закрыт на " + 
                  String(output.eev_correction) + " шагов");
}

// Применение PID регулирования (без изменений)
void EEVController::applyPID(const SensorData& sensors, ControlOutput& output) {
    float current_sh = sensors.evaporator_out - sensors.refrigerant_out;
    
    // Обновляем PID для суперперегрева
    unsigned long now = millis();
    float dt = (now - pid_superheat.last_update) / 1000.0f;
    
    if (dt > 0) {
        float error = config.target_superheat - current_sh;
        
        // Пропорциональная составляющая
        float p = pid_superheat.kp * error;
        
        // Интегральная составляющая
        pid_superheat.integral += pid_superheat.ki * error * dt;
        pid_superheat.integral = constrain(pid_superheat.integral, -50.0f, 50.0f);
        
        // Дифференциальная составляющая
        float d = 0;
        if (dt > 0.1f) { // Минимальный интервал для дифференцирования
            d = pid_superheat.kd * (error - pid_superheat.last_error) / dt;
            pid_superheat.last_error = error;
        }
        
        // Суммарный выход
        float output_pid = p + pid_superheat.integral + d;
        
        // Преобразуем в шаги EEV
        int correction = (int)output_pid;
        correction = constrain(correction, -config.eev_max_step, config.eev_max_step);
        
        // Применяем только если достаточно большое
        if (abs(correction) >= 1) {
            output.eev_correction = correction;
            output.status_message = "PID: SH=" + String(current_sh, 1) + 
                                   "°C, корр=" + String(correction);
        }
        
        pid_superheat.last_update = now;
    }
    
    // Дополнительная коррекция при низких оборотах компрессора
    if (sensors.compressor_rpm < 30 && sensors.mode == 1) {
        output.eev_correction += 2; // Закрываем EEV
        output.status_message += " (низкие RPM)";
    }
}

// Конфигурационные методы (добавлен setIdlePosition)
void EEVController::setTargetSuperheat(float sh) {
    config.target_superheat = constrain(sh, 4.0f, 15.0f);
}

void EEVController::setLimits(int min_pos, int max_pos, int max_step) {
    config.eev_min = min_pos;
    config.eev_max = max_pos;
    config.eev_max_step = max_step;
    current_eev_position = constrain(current_eev_position, min_pos, max_pos);
}

void EEVController::setIdlePosition(int position) {
    config.idle_eev_position = constrain(position, config.eev_min, config.eev_max);
}

void EEVController::setPIDParams(float kp, float ki, float kd) {
    pid_superheat.kp = kp;
    pid_superheat.ki = ki;
    pid_superheat.kd = kd;
}

// Методы управления состоянием (добавлен resetToIdle)
SystemState EEVController::getState() const {
    return current_state;
}

void EEVController::resetToIdle() {
    current_state = SystemState::IDLE;
    state_start_time = millis();
    current_eev_position = config.idle_eev_position;
    
    // Сброс интегралов PID
    pid_superheat.integral = 0.0f;
    pid_condenser.integral = 0.0f;
}

void EEVController::forceState(SystemState new_state) {
    current_state = new_state;
    state_start_time = millis();
}

// Геттеры (добавлен isCompressorAllowedToChange)
int EEVController::getCurrentEEVPosition() const {
    return current_eev_position;
}

float EEVController::getCurrentSuperheat(const SensorData& sensors) const {
    return sensors.evaporator_out - sensors.refrigerant_out;
}

// Расчет текущего суперперегрева
void EEVController::calculateSuperheat(const SensorData& sensors, float& sh) const {
    sh = sensors.evaporator_out - sensors.refrigerant_out;
}

bool EEVController::isCompressorAllowedToChange(const SensorData& sensors) const {
    // В IDLE и SAFETY_HOLD изменения компрессора не разрешены
    if (current_state == SystemState::IDLE || 
        current_state == SystemState::SAFETY_HOLD ||
        current_state == SystemState::FAULT) {
        return false;
    }
    
    // Проверка времени с последней коррекции EEV
    if (millis() - last_correction_time < config.compressor_delay * 1000) {
        return false;
    }
    
    return true;
}