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
    current_eev_position = 200; // Начальная позиция в idle
    state_start_time = millis();
    system_start_time = millis();
    last_correction_time = 0;
    
    // Конфигурация по умолчанию
    config.target_superheat = 8.0f;
    config.min_superheat = 3.0f;
    config.max_superheat = 15.0f;
    config.condenser_limit = 55.0f;
    config.freeze_protection = 2.0f;
    config.eev_min = 50;
    config.eev_max = 250;
    config.eev_max_step = 10;
    config.compressor_delay = 15;
    config.idle_eev_position = 200; // EEV наполовину открыт в idle
    config.adaptation_time_ms = 60000; // 1 минута адаптации
    config.load_change_threshold = 20; // 20% изменение нагрузки
    
    // Адаптивные настройки
    adaptive.SH_opt = 8.0f;
    adaptive.previous_load = 0.0f;
    adaptive.last_load_change = millis();
    
    // PID параметры по умолчанию
    pid_superheat.kp = 2.0f;
    pid_superheat.ki = 0.02f;
    pid_superheat.kd = 0.4f;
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
        .target_sh = adaptive.SH_opt, // Используем адаптивную уставку
        .state = current_state,
        .status_message = "",
        .safety_triggered = false,
        .adaptive_target_sh = adaptive.SH_opt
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
        if (current_state != SystemState::ADAPTING) {
            handleSafety(sensors, output);
        }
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
        case SystemState::ADAPTING:
            // Проверяем изменение нагрузки
            checkLoadChange(sensors);
            if (current_state == SystemState::ADAPTING) {
                handleAdaptation(sensors, output);
            } else {
                handleRunning(sensors, output);
            }
            break;
            
        case SystemState::FAULT:
            // В аварийных состояниях не делаем коррекций
            output.eev_correction = 0;
            output.status_message = "Система в аварийном режиме";
            break;

        case SystemState::SAFETY_HOLD:
            handleSafetyHold(sensors, output);
            break;
    }
    
    // Обновляем позицию EEV
    if (output.eev_correction != 0) {
        int new_position = current_eev_position + output.eev_correction;
        
        // ПРОВЕРКА ГРАНИЦ
        if (new_position < config.eev_min) {
            output.eev_correction = config.eev_min - current_eev_position;
            output.status_message += " (достигнут минимум)";
        }
        else if (new_position > config.eev_max) {
            output.eev_correction = config.eev_max - current_eev_position;
            output.status_message += " (достигнут максимум)";
        }
        
        // Применяем коррекцию
        current_eev_position += output.eev_correction;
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

// Расчет погодного коэффициента
float EEVController::calculateWeatherFactor(float outdoor_temp) const {
    // outdoor_temp - наружная температура (T0)
    // Чем холоднее на улице, тем ниже уставка SH
    // Диапазон -20°C...+30°C -> коэффициент 0.3...1.0
    
    float temp = constrain(outdoor_temp, -20.0f, 30.0f);
    float factor = mapFloat(temp, -20.0f, 30.0f, 0.3f, 1.0f);
    
    return factor;
}

// Вспомогательная функция для преобразования
float EEVController::mapFloat(float x, float in_min, float in_max, float out_min, float out_max) const {
    return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

// Обработка режима ожидания (IDLE)
void EEVController::handleIdle(const SensorData& sensors, ControlOutput& output) {
    output.adaptive_target_sh = adaptive.SH_opt;
    
    // В режиме ожидания двигаем EEV к позицию ожидания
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
    output.adaptive_target_sh = adaptive.SH_opt;
    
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
    output.adaptive_target_sh = adaptive.SH_opt;
    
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

// Обработка рабочего режима
void EEVController::handleRunning(const SensorData& sensors, ControlOutput& output) {
    output.adaptive_target_sh = adaptive.SH_opt;
    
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
            
            // Если были в ADAPTING, возвращаемся в RUNNING
            if (current_state == SystemState::ADAPTING) {
                output.status_message = "✅ Адаптация завершена, SH_opt = " + String(adaptive.SH_opt, 1) + "°C";
            }
        } else {
            output.status_message = "Стабилизация...";
            return;
        }
    }
    
    // Применяем PID регулирование
    applyPID(sensors, output);
}

// Проверка изменения нагрузки
void EEVController::checkLoadChange(const SensorData& sensors) {
    // Для простоты используем только обороты компрессора как индикатор нагрузки
    // В будущем можно добавить airflow_percent и delta_T
    
    static float last_rpm = 0;
    static unsigned long last_check = 0;
    
    if (millis() - last_check < 5000) return; // Проверяем каждые 5 секунд
    
    last_check = millis();
    
    if (last_rpm > 0) {
        float load_change = abs(sensors.compressor_rpm - last_rpm) / last_rpm * 100.0f;
        
        if (load_change >= config.load_change_threshold) {
            // Нагрузка изменилась более чем на 20%
            adaptive.last_load_change = millis();
            // В будущем здесь можно вызвать сброс адаптивной уставки
            // resetAdaptiveSettings(sensors.outdoor_temp);
        }
    }
    
    last_rpm = sensors.compressor_rpm;
}

// Обработка адаптации после аварии
void EEVController::handleAdaptation(const SensorData& sensors, ControlOutput& output) {
    output.adaptive_target_sh = adaptive.SH_opt;
    
    unsigned long adaptation_time = millis() - state_start_time;
    
    // 1. Первые 60 секунд после аварии - адаптация
    if (adaptation_time < config.adaptation_time_ms) {
        // Ждем стабилизации системы
        output.status_message = "🔄 Адаптация: ожидание стабилизации " + 
                              String((config.adaptation_time_ms - adaptation_time) / 1000) + "сек";
        output.eev_correction = 0; // Не двигаем EEV во время адаптации
        return;
    }
    
    // 2. После стабилизации - устанавливаем новую уставку
    float current_sh = getCurrentSuperheat(sensors);
    float new_SH_opt = current_sh;// - 0.5f; // SH_opt = SH - 0.5
    
    // Ограничиваем минимальное значение
    new_SH_opt = max(new_SH_opt, config.min_superheat);
    
    // Устанавливаем новую уставку
    adaptive.SH_opt = new_SH_opt;
    config.target_superheat = new_SH_opt; // Обновляем и основную уставку
    
    // 3. Возвращаемся в рабочий режим
    // current_state = SystemState::STABILIZING;
    current_state = SystemState::RUNNING;
    state_start_time = millis();
    
    output.status_message = "✅ Новая уставка SH: " + String(adaptive.SH_opt, 1) + "°C";
    Serial.println("🔄 Адаптация завершена. SH_opt = " + String(adaptive.SH_opt, 1) + "°C");
}

// Сброс адаптивных настроек (вызывается извне при изменении нагрузки)
void EEVController::resetAdaptiveSettings(float outdoor_temp) {
    // 1. Рассчитываем погодный коэффициент
    float weather_factor = calculateWeatherFactor(outdoor_temp);
    
    // 2. Устанавливаем стартовую уставку: SH_min + (SH_max - SH_min) * weather_factor
    adaptive.SH_opt = config.min_superheat + (config.max_superheat - config.min_superheat) * weather_factor;
    config.target_superheat = adaptive.SH_opt; // Синхронизируем
    
    Serial.println("🔄 Сброс адаптивной уставки: " + String(adaptive.SH_opt, 1) + "°C (weather factor: " + String(weather_factor, 2) + ")");
}

bool EEVController::checkSafety(const SensorData& sensors, ControlOutput& output) {
    static float prev_sh = 0;
    static unsigned long prev_time = 0;
    static float sh_rate = 0;
    
    float current_sh = sensors.evaporator_out - sensors.refrigerant_out;
    float predicted_sh = current_sh;
    unsigned long now = millis();
    
        // Игнорировать проверки в нерабочих состояниях
    if (current_state == SystemState::IDLE || 
        current_state == SystemState::FAULT || 
        current_state == SystemState::SAFETY_HOLD) {
        return false;
    }
    
    // Игнорировать первые 120 секунд после перехода в STARTUP
    if (current_state == SystemState::STARTUP) {
        static unsigned long startup_safety_delay = 0;
        if (startup_safety_delay == 0) {
            startup_safety_delay = millis();
        }
        
        if (millis() - startup_safety_delay < 120000) { // 120 секунд
            return false;
        }
    }

    // 1. Расчет скорости изменения SH
    if (prev_time > 0 && now - prev_time > 200) { // Минимум 200 мс
        float dt = (now - prev_time) / 1000.0f;
        sh_rate = (current_sh - prev_sh) / dt;
        
        // 2. Предсказание на 3 секунды вперед
        predicted_sh = current_sh + sh_rate * 60.0f; //* 300.0f; // 5 минут = 300 секунд
        
        // 3. Авария если:
        // а) Падает быстро И предсказание опасно
        // б) Или уже опасно низкий
        if (sh_rate < -0.05f && predicted_sh < 3.0f) {
            output.status_message = "⚠️ Опасная тенденция SH: " + 
                                  String(current_sh, 1) + "°C → " + 
                                  String(predicted_sh, 1) + "°C через 3 сек";
            prev_sh = current_sh;
            prev_time = now;
            return true;
        }
        
        prev_sh = current_sh;
        prev_time = now;
    }
    else if (prev_time == 0) {
        prev_sh = current_sh;
        prev_time = now;
    }
    
    // 4. Экстренная авария по абсолютному значению
    if (current_sh <= 3.0f) {
        output.status_message = "⚠️ Критический SH: " + String(current_sh, 1) + "°C";
        return true;
    }
    
    // 5. Если авария по скорости - переход в режим адаптации
    if (sh_rate < -0.05f && predicted_sh < 3.0f) {
        // Вместо перехода в SAFETY_HOLD сразу, переходим в ADAPTING
        if (current_state != SystemState::ADAPTING) {
            current_state = SystemState::ADAPTING;
            state_start_time = millis();
            
            // Закрываем EEV для защиты (+10 шагов)
            int safety_correction = 10;
            int new_pos = current_eev_position + safety_correction;
            if (new_pos <= config.eev_max) {
                output.eev_correction = safety_correction;
            }
            
            output.status_message = "🔄 Адаптация после опасного падения SH";
            Serial.println("🔄 Переход в режим адаптации SH");
            return true;
        }
    }
    
    // 6. Опасная температура конденсатора 
    if (sensors.condenser_temp >= config.condenser_limit) {
        output.status_message = "⚠️ Опасная Tконд: " + 
                               String(sensors.condenser_temp, 1) + "°C";
        return true;
    }
    
    return false;
}

// Обработка аварийной ситуации 
void EEVController::handleSafety(const SensorData& sensors, ControlOutput& output) {
    output.adaptive_target_sh = adaptive.SH_opt;
    
    // В аварийной ситуации закрываем EEV
    int safety_correction = 30;
    
    // Проверяем границы
    int new_pos = current_eev_position + safety_correction;
    if (new_pos <= config.eev_max) {
        output.eev_correction = safety_correction;
    } else {
        output.eev_correction = config.eev_max - current_eev_position;
    }
    current_eev_position += output.eev_correction;

    // Переходим в состояние безопасности
    current_state = SystemState::SAFETY_HOLD;
    state_start_time = millis();
    
    Serial.println("🚨 " + output.status_message + " - EEV закрыт на " + 
                  String(output.eev_correction) + " шагов, SAFETY_HOLD на 60с");
}

// Автоматический выход из SAFETY_HOLD
void EEVController::handleSafetyHold(const SensorData& sensors, ControlOutput& output) {
    unsigned long hold_time = millis() - state_start_time;
    
    // 1. Первые 60 секунд - просто ждем
    if (hold_time <= 60000) {
        int remaining_sec = (60000 - hold_time) / 1000;
        output.status_message = "⏳ SAFETY_HOLD: " + String(remaining_sec) + "с до проверки";
        output.eev_correction = 0; // Никаких движений EEV
        return;
    }
    
    // 2. После 60 секунд - проверяем условия для выхода
    float current_sh = sensors.evaporator_out - sensors.refrigerant_out;
    
    // Условия выхода:
    // - SH восстановился выше безопасного уровня
    // - Температура конденсатора в норме
    // - Система включена и компрессор может работать
    bool sh_ok = current_sh > config.min_superheat +0.5f; // >3,5°C
    bool condenser_ok = sensors.condenser_temp < config.condenser_limit - 10.0f; // <45°C
    bool system_ok = sensors.system_enabled && sensors.compressor_running;
    
    if (sh_ok && condenser_ok && system_ok) {
        current_state = SystemState::ADAPTING;
        state_start_time = millis();
        
        output.status_message = "🔄 Выход из SAFETY_HOLD → ADAPTING";
        Serial.println("🔄 EEV: Выход из защиты, переход в адаптацию");
 
        // output.status_message = "✅ Выход из SAFETY_HOLD, перезапуск системы";
        // Serial.println("✅ EEVController: Выход из SAFETY_HOLD, SH=" + 
                    //   String(current_sh, 1) + "°C, Tконд=" + 
                    //   String(sensors.condenser_temp, 1) + "°C");
    } else {
        // Условия не выполнены, остаемся в SAFETY_HOLD
        output.status_message = "⏳ SAFETY_HOLD: ожидание (SH=" + 
                              String(current_sh, 1) + "°C, Tконд=" + 
                              String(sensors.condenser_temp, 1) + "°C)";
        
        // Можно добавить небольшую коррекцию для помощи восстановлению
        if (current_sh < config.min_superheat) {
            // SH все еще низкий - закрываем EEV еще немного
            int safety_correction = 5;
            int new_pos = current_eev_position + safety_correction;
            if (new_pos <= config.eev_max) {
                output.eev_correction = safety_correction;
                output.status_message += ", закрываем EEV на " + String(safety_correction);
            }
        }
    }
}

// Применение PID регулирования (обновлено для работы с адаптивной уставкой)
void EEVController::applyPID(const SensorData& sensors, ControlOutput& output) {
    float current_sh = sensors.evaporator_out - sensors.refrigerant_out;
    
    output.adaptive_target_sh = adaptive.SH_opt;
    
    // Обновляем PID для суперперегрева
    unsigned long now = millis();
    float dt = (now - pid_superheat.last_update) / 1000.0f;
    
    if (dt > 0) {
        //  float error = adaptive.SH_opt - current_sh; // Используем адаптивную уставку
        //  float error = current_sh - adaptive.SH_opt; // инверсия
         int direction = -1; // 1 = прямое, -1 = обратное
         float error = (adaptive.SH_opt - current_sh) * direction;

        // 1. Сброс интеграла при изменении знака ошибки
        static float last_error_sign = 0;
        float error_sign = (error > 0) ? 1.0f : (error < 0) ? -1.0f : 0.0f;
        
        if (last_error_sign != 0 && error_sign != 0 && 
            last_error_sign != error_sign) {
            // Ошибка сменила знак - сбросить часть интеграла
            pid_superheat.integral *= 0.3f;
        }
        last_error_sign = error_sign;

        // Пропорциональная составляющая
        float p = pid_superheat.kp * error;
        
        // Интегральная составляющая
        pid_superheat.integral += pid_superheat.ki * error * dt;
        pid_superheat.integral = constrain(pid_superheat.integral, -10.0f, 10.0f);
        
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
                                   "°C, корр=" + String(correction) +
                                   " (цель=" + String(adaptive.SH_opt, 1) + "°C)";
            // Логирование для отладки
            Serial.print("PID: SH="); Serial.print(current_sh, 1);
            Serial.print("°C, цель="); Serial.print(adaptive.SH_opt, 1);
            Serial.print("°C, ошибка="); Serial.print(error, 2);
            Serial.print(", корр="); Serial.print(correction);
            Serial.print(", eev="); Serial.print(current_eev_position);
            Serial.print("→"); Serial.print(current_eev_position + correction);
            Serial.print(", P="); Serial.print(p, 1);
            Serial.print(", I="); Serial.print(pid_superheat.integral, 1);
            Serial.print(", D="); Serial.println(d, 1);                       
        }
        
        pid_superheat.last_update = now;
    }
    
    // Дополнительная коррекция при низких оборотах компрессора
    if (sensors.compressor_rpm <= 45 && sensors.mode == 1) {
        output.eev_correction += 2; // Закрываем EEV
        output.status_message += " (низкие RPM)";
    }
}

// void EEVController::applyPID(const SensorData& sensors, ControlOutput& output) {
//     float current_sh = sensors.evaporator_out - sensors.refrigerant_out;
    
//     output.adaptive_target_sh = adaptive.SH_opt;
    
//     unsigned long now = millis();
//     float dt = (now - pid_superheat.last_update) / 1000.0f;
    
//     if (dt > 0 && dt < 10.0f) { // Добавить верхний предел dt
//         // Правильная формула (ваша работает):
//         int direction = -1;
//         float error = (adaptive.SH_opt - current_sh) * direction;
        
//         // ========== ИСПРАВЛЕНИЯ ==========
        
//         // 1. Сброс интеграла при изменении знака ошибки
//         static float last_error_sign = 0;
//         float error_sign = (error > 0) ? 1.0f : (error < 0) ? -1.0f : 0.0f;
        
//         if (last_error_sign != 0 && error_sign != 0 && 
//             last_error_sign != error_sign) {
//             // Ошибка сменила знак - сбросить часть интеграла
//             pid_superheat.integral *= 0.3f;
//         }
//         last_error_sign = error_sign;
        
//         // 2. Меньшие коэффициенты
//         float p = pid_superheat.kp * error;
        
//         // 3. Меньший интегральный коэффициент
//         pid_superheat.integral += pid_superheat.ki * 0.5f * error * dt; // Уменьшить
        
//         // 4. Сильное ограничение интеграла
//         pid_superheat.integral = constrain(pid_superheat.integral, -5.0f, 5.0f);
        
//         // 5. Дифференциальная
//         float d = 0;
//         if (dt > 0.1f && dt < 2.0f) {
//             d = pid_superheat.kd * (error - pid_superheat.last_error) / dt;
//             pid_superheat.last_error = error;
//         }
        
//         // 6. Сумма с весами
//         float output_pid = p + pid_superheat.integral + d * 0.5f;
        
//         // 7. Преобразование
//         int correction = (int)output_pid;
//         correction = constrain(correction, -config.eev_max_step, config.eev_max_step);
        
//         // 8. Мертвая зона ±0.3°C
//         // if (abs(error) < 0.3f && abs(correction) < 3) {
//         //     correction = 0;
//         //     output.status_message = "PID: в мертвой зоне";
//         // }
        
//         // 9. Применение
//         if (abs(correction) >= 1) {
//             output.eev_correction = correction;
            
//             // Логирование
//             Serial.print("PID: SH="); Serial.print(current_sh, 1);
//             Serial.print("°, цель="); Serial.print(adaptive.SH_opt, 1);
//             Serial.print("°, err="); Serial.print(error, 2);
//             Serial.print(", P="); Serial.print(p, 2);
//             Serial.print(", I="); Serial.print(pid_superheat.integral, 2);
//             Serial.print(", D="); Serial.print(d, 2);
//             Serial.print(", sum="); Serial.print(output_pid, 2);
//             Serial.print(", корр="); Serial.print(correction);
//             Serial.print(", eev="); Serial.print(current_eev_position);
//             Serial.print("→"); Serial.println(current_eev_position + correction);
//         }
        
//         pid_superheat.last_update = now;
//     }
// }

// Установка значений нагрузки (вызывается из основного кода)
void EEVController::setLoadValues(float airflow_percent, int compressor_rpm, float delta_T) {
    // Сохраняем для будущих вычислений
    // Пока просто логируем, в будущем можно использовать для расчета коэффициента нагрузки
    adaptive.previous_load = (airflow_percent + compressor_rpm / 10.0f) / 2.0f;
}

// Конфигурационные методы (добавлен setIdlePosition)
void EEVController::setTargetSuperheat(float sh) {
    adaptive.SH_opt = sh; // Синхронизируем адаптивную уставку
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

// Геттеры
int EEVController::getCurrentEEVPosition() const {
    return current_eev_position;
}

float EEVController::getAdaptiveTargetSH() const {
    return adaptive.SH_opt;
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