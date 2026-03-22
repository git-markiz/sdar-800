// @todo прийти к схеме:
// запуск - стабилизация -(опасность)- адаптация -(возврат)- стабилизация - оптимизация. из любого состояния выход в fault и в idle
// запуск(STARTUP) по таблице. 
// после запуск(STARTUP) включаем метод отслеживания тренда супереперегрева с окном в 60 секунд (это неточно. нужен анализ и подбор эффективного алгоритма построения тренда в высокоинерционной системе)
// при предсказании значения SH ниже критического (2грд С) переход в состояние адаптация(ADAPTING). при стабильной скорости SH (+- 0.1грд) переход в состояние оптимизации(OPTIMAZING)
// работа(RUNNING) - работа пид для поддержания SH. при опасных отклонениях переход в адаптацию (ADAPTING)
// стабилизация(STABILIZING) - так как система может разбалансироваться ожидание нормализации трендов около 2х минут. в конце изменение уставки и переход в рабочий режим. 
// адаптация(ADAPTING) - анализ трендов и выбор позиции EEV в котором было норм., либо аварийное закрытие EEV(+15). переход в стабилизацию(STABILIZING) и установка запрета оптимизации до изменения: оборотов компрессора, скорости вентиляторов ПВУ, кпд рекуператора(вместо тепературы притока)
// оптимизация(OPTIMAZING) - уменьшение значения текущего положения EEV на небольшой шаг и ожидание роста и стабилизации SH (по трендам) в режиме стабилизация(STABILIZING) если нет опасных отклонений - новая уставка SH. если авария то больше не искать

// eev_controller.cpp - Реализация инкапсулированного контроллера EEV
#include "eev_controller.h"
#include "src/domain/domain_feature_flags.h"

// Таблица безопасного запуска
// @todo как вариант 5минутный старт на 125 но можно "хлебнуть компрессором" 
const EEVController::StartupPoint EEVController::startup_table[6] = {
    {0,   4.0,  150},
    {30,  4.5,  140},
    {60,  5.0,  130},
    {90,  6.0,  120},
    {110, 7.0,  110},
    {120, 13.5,  105}

    // {0,   4.0, 190},
    // {30,  4.5, 175},
    // {60,  5.0,  160},
    // {90,  6.0,  145},
    // {110, 7.0,  125},
    // {120, 13.5,  115}
    
    // {0,   12.0, 190},
    // {30,  10.3, 170},
    // {60,  8.7,  130},
    // {120, 7.8,  100},
    // {180, 7.4,  80},
    // {240, 7.0,  70}
};

// Конструктор
EEVController::EEVController() {
    current_state = EevState::IDLE;
    current_eev_position = 200; // Начальная позиция в idle
    defrost_target_position_ = 0;
    state_start_time = millis();
    system_start_time = millis();
    last_correction_time = 0;
    // defrost_mode = false;
    
    // Конфигурация по умолчанию
    config.target_superheat = 13.5f;
    config.min_superheat = 2.0f;
    config.max_superheat = 15.0f;
    config.condenser_limit = 55.0f;
    config.freeze_protection = 2.0f;
    config.eev_min = 70;
    config.eev_max = 250;
    config.eev_max_step = 10;
    config.compressor_delay = 5;
    config.idle_eev_position = 200; // EEV приоткрыт (250 закрыт. если точно закрыть то надо до 500)
    // config.defrost_eev_position = 190;
    config.adaptation_time_ms = 60000; // 1 минута адаптации
    config.load_change_threshold = 20; // 20% изменение нагрузки
    
    // Адаптивные настройки
    adaptive.SH_opt = 8.0f;
    adaptive.previous_load = 0.0f;
    adaptive.last_load_change = millis();
    
    // Для отслеживания максимального SH перед падением
    max_sh_before_drop = 0;
    tracking_max_sh = false;


    // PID параметры по умолчанию
    pid_superheat.setpoint = config.target_superheat; // Целевое значение
    pid_superheat.Kp = 0.2f;    // Пропорциональный
    pid_superheat.Ki = 0.00002f;   // Интегральный  
    pid_superheat.Kd = 0.03f;    // Дифференциальный
    // pid_superheat.setMode(ON_RATE);    // Дискретный режим/ это ошибка нужен ON_ERROR
    pid_superheat.setDirection(REVERSE); // обатное регулирование
    pid_superheat.setLimits(-config.eev_max_step, config.eev_max_step);
    pid_superheat.setDt(1200); // Время дискретизации 1сек так как вызов регулятора 1р в 5 секунд в методе WorkERV()
    
    // PID для температуры (внешний контур) - ТАКИЕ ЖЕ НАСТРОЙКИ КАК У SH
    pid_temperature.setpoint = 0; // Нулевая ошибка температуры
    pid_temperature.Kp = 0.5f;    // Такие же коэффициенты
    pid_temperature.Ki = 0.0001f;  
    pid_temperature.Kd = 0.03f;
    // pid_temperature.setMode(ON_RATE);    
    pid_temperature.setDirection(REVERSE); // Прямое регулирование
    pid_temperature.setLimits(-4.0f, 4.0f); // Ограничение коррекции SH (±2°C)
    pid_temperature.setDt(1200); // Время дискретизации 12 сек (в 10 раз медленнее)
}

// Инициализация
void EEVController::initialize() {
    current_state = EevState::IDLE;
    state_start_time = millis();
    system_start_time = millis();
    current_eev_position = config.idle_eev_position;
    
    // Сброс интегралов PID
    // pid_superheat.integral = 0.0f;
    // pid_condenser.integral = 0.0f;
    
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
    
    // Принудительное состояние DEFROST по флагу оттайки
#if FF_S4_EEV_SERVICE
    // Guard (S4): не переходить в DEFROST из SAFETY_HOLD — защита имеет приоритет
    if (sensors.defrost_mode) {
        if (current_state == EevState::SAFETY_HOLD) {
            output.status_message = "EEV: DEFROST blocked, in SAFETY_HOLD";
            // не переходим в DEFROST
        } else if (current_state != EevState::DEFROST) {
            current_state = EevState::DEFROST;
            state_start_time = millis();
            output.status_message = "EEV: переход в режим DEFROST";
        }
    } else if (current_state == EevState::DEFROST) {
#else
    // Legacy: без блокировки DEFROST из SAFETY_HOLD
    if (sensors.defrost_mode) {
        if (current_state != EevState::DEFROST) {
            current_state = EevState::DEFROST;
            state_start_time = millis();
            output.status_message = "EEV: переход в режим DEFROST";
        }
    } else if (current_state == EevState::DEFROST) {
#endif
        // После завершения оттайки возвращаемся в IDLE, затем штатный запуск
        current_state = EevState::IDLE;
        state_start_time = millis();
        output.status_message = "EEV: выход из DEFROST → IDLE";
    }
    
    // Проверка условий для перехода в IDLE
    if (shouldTransitionToIdle(sensors) && current_state != EevState::IDLE) {
        current_state = EevState::IDLE;
        state_start_time = millis();
        output.status_message = "Переход в режим ожидания (IDLE)";
    }
    
    // Проверка безопасности (высший приоритет)
    if (checkSafety(sensors, output)) {
        output.safety_triggered = true;
        if (current_state != EevState::ADAPTING &&
            current_state != EevState::STABILIZING ) {
            handleSafety(sensors, output);
            return;
        }
        // return; - перенес выше чтобы от
    }
    
    // Обработка по текущему состоянию
    switch (current_state) {
        case EevState::IDLE:
            handleIdle(sensors, output);
            break;
            
        case EevState::STARTUP:
            handleStartup(sensors, output);
            break;
            
        case EevState::STABILIZING:
            handleStabilizing(sensors, output);
            break;

        case EevState::RUNNING:
            // Проверяем изменение нагрузки
            // checkLoadChange(sensors);
            handleRunning(sensors, output);
            break;

        case EevState::ADAPTING:
            handleAdaptation(sensors, output);
            break;
            
        case EevState::FAULT:
            // В аварийных состояниях не делаем коррекций
            output.eev_correction = 0;
            output.status_message = "Система в аварийном режиме";
            break;

        case EevState::SAFETY_HOLD:
            handleSafetyHold(sensors, output);
            break;

        case EevState::DEFROST:
            handleDefrost(sensors, output);
            break;
    }
    
    // Обновляем позицию EEV
    if (output.eev_correction != 0) {
        int new_position = current_eev_position + output.eev_correction;
        int pos_min = (current_state == EevState::DEFROST) ? 0 : config.eev_min;
        int pos_max = (current_state == EevState::DEFROST) ? 500 : config.eev_max;

        if (new_position < pos_min) {
            output.eev_correction = pos_min - current_eev_position;
            output.status_message += " (достигнут минимум)";
        }
        else if (new_position > pos_max) {
            output.eev_correction = pos_max - current_eev_position;
            output.status_message += " (достигнут максимум)";
        }

        current_eev_position += output.eev_correction;
        output.eev_position = current_eev_position;
        last_correction_time = millis();
    }
}

void EEVController::setDefrostTargetPosition(int position) {
    defrost_target_position_ = position;
}

int EEVController::getDefrostTargetPosition() const {
    return defrost_target_position_;
}

// Обработчик режима оттайки: ведём EEV к целевой позиции от DefrostController
void EEVController::handleDefrost(const SensorData& sensors, ControlOutput& output) {
    (void)sensors;
    unsigned long defrost_time_s = (millis() - state_start_time) / 1000;
    int target = defrost_target_position_;
    int correction = target - current_eev_position;
    if (correction != 0) {
        correction = constrain(correction, -config.eev_max_step, config.eev_max_step);
        output.eev_correction = correction;
    }
    output.status_message = "Defrost pos=" + String(target) + " t=" + String(defrost_time_s) + "s";
}

// Проверка условий для перехода в IDLE
bool EEVController::shouldTransitionToIdle(const SensorData& sensors) {
    // Не переходить в IDLE во время оттайки (включая фазы с остановкой компрессора).
    if (current_state == EevState::DEFROST || sensors.defrost_mode) {
        return false;
    }
    // Условия для перехода в IDLE:
    // 1. Система выключена или 2. Компрессор не работает
    if (!sensors.system_enabled || !sensors.compressor_running || sensors.compressor_rpm <= 0) {
        adaptive.SH_opt = config.target_superheat; // сброс уставки на дефолтную
        return true;
    }
    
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
        current_state = EevState::STARTUP;
        state_start_time = millis();
        system_start_time = millis();
        output.status_message = "Запуск системы...";
        
        // Сбрасываем анализатор тренда
        resetTrendAnalyzer();

        // Сброс интегралов PID при старте
        // pid_superheat.integral = 0.0f;
        // pid_condenser.integral = 0.0f;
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
    // adaptive.SH_opt = config.target_superheat;
    output.adaptive_target_sh = adaptive.SH_opt;
    
    // Проверка, не вернулись ли мы в IDLE
    if (shouldTransitionToIdle(sensors)) {
        current_state = EevState::IDLE;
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
    adaptive.SH_opt = calculateBaseTargetSH(point->target_sh, sensors);
    // adaptive.SH_opt = point->target_sh;
    output.target_sh = adaptive.SH_opt;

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
    
    // Переход к стабилизации через 3 минуты
    if (runtime > 180 ) {
        current_state = EevState::STABILIZING;
        state_start_time = millis();
        output.status_message = "✅ Запуск завершен, переход к стабилизации";
    }
}


// Обработка режима стабилизации
void EEVController::handleStabilizing(const SensorData& sensors, ControlOutput& output) {
    
    // Проверка, не вернулись ли мы в IDLE
    if (shouldTransitionToIdle(sensors)) {
        current_state = EevState::IDLE;
        output.status_message = "Переход в IDLE (компрессор остановлен)";
        return;
    }
    static unsigned long start_stab_time = 0;    

    float sh_rate, predicted_sh;
    float current_sh = getCurrentSuperheat(sensors);
    monitorSHRate(current_sh, &sh_rate, &predicted_sh);
    
    // Если в состоянии стабилизации - больше 3минут
    // @todo можно попробовать здесь прикрыть на +5 EEV
    if (millis() - state_start_time > 180000) {
        output.status_message = "⚠️ Стабилизация провалилась, переходим и пробуем ПИД как есть";
        adaptive.SH_opt = calculateBaseTargetSH(current_sh, sensors); // -0.1

        current_state = EevState::RUNNING;
        state_start_time = millis();
        return;
    }

    

    // Простая логика:
    if (abs(sh_rate) < 0.01f ) { // Стабилен для ПИД (±0.6°C/мин)
        start_stab_time = millis();
    } else {
        start_stab_time = 0; // сброс отметки начала стабильности
        return;
    }

    if ( millis() - start_stab_time > 60000 ) { 

        // @todo ПРОВЕРИТЬ! Сравниваем уставку SH после стабилизации с исходной
        // float SH_base  = calculateBaseTargetSH(current_sh, sensors); // -0.1
        // if (SH_base > adaptive.SH_opt) {
        //     adaptive.SH_opt = SH_base;
        // }
        adaptive.SH_opt = calculateBaseTargetSH(current_sh, sensors); // -0.1

        current_state = EevState::RUNNING;
        state_start_time = millis();
        Serial.println("✅ Стабилизация: SH стабилизирован, база=" + 
                    String(adaptive.SH_opt, 1) + "°C");
    }
    
}

// Обработка рабочего режима
void EEVController::handleRunning(const SensorData& sensors, ControlOutput& output) {
    output.adaptive_target_sh = adaptive.SH_opt;
    
    // Проверка, не вернулись ли мы в IDLE
    if (shouldTransitionToIdle(sensors)) {
        current_state = EevState::IDLE;
        output.status_message = "Переход в IDLE (компрессор остановлен)";
        return;
    }
    
    // Проверяем время с последней коррекции
    if (millis() - last_correction_time < 1000) {
        return; // Минимальный интервал 1 секунда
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
// void EEVController::handleAdaptation(const SensorData& sensors, ControlOutput& output) {
//     output.adaptive_target_sh = adaptive.SH_opt;
    
//     unsigned long adaptation_time = millis() - state_start_time;

//     // при включении режима закрываем EEV для защиты (+15 шагов)
//     if (adaptation_time < 100) {
//         output.eev_correction = 15;
//         output.status_message = "🔄 Адаптация: 🛡️ Закрытие EEV +15 для защиты";
//         return;
//     }

//     // 1. Первые 60 секунд после аварии - адаптация
//     if (adaptation_time < config.adaptation_time_ms) {
//         // Ждем стабилизации системы
//         output.status_message = "🔄 Адаптация: ожидание стабилизации " + 
//                               String((config.adaptation_time_ms - adaptation_time) / 1000) + "сек";
//         output.eev_correction = 0; // Не двигаем EEV во время адаптации
//         return;
//     }
    
//     // 2. После стабилизации - устанавливаем новую уставку
//     float current_sh = getCurrentSuperheat(sensors);
//     float new_SH_opt = current_sh;// - 0.5f; // SH_opt = SH - 0.5
    
//     // Ограничиваем минимальное значение
//     // new_SH_opt = max(new_SH_opt, config.min_superheat);
    
//     // Устанавливаем новую уставку
//     adaptive.SH_opt = calculateBaseTargetSH(new_SH_opt, (float)sensors.compressor_rpm);
    
//     // 3. Возвращаемся в рабочий режим
//     // current_state = EevState::STABILIZING;
//     current_state = EevState::RUNNING;
//     state_start_time = millis();
        
//     output.status_message = "✅ Новая уставка SH: " + String(adaptive.SH_opt, 1) + "°C";
//     Serial.println("🔄 Адаптация завершена. SH_opt = " + String(adaptive.SH_opt, 1) + "°C");
// }

void EEVController::handleAdaptation(const SensorData& sensors, ControlOutput& output) {
    static float prev_sh = 0;
    static unsigned long prev_time = 0;
    
    unsigned long adaptation_time = millis() - state_start_time;
    unsigned long stab_time = 0;

    // при включении режима закрываем EEV для защиты (+15 шагов)
    if (adaptation_time < 100) {
        output.eev_correction = 15;
        output.status_message = "🔄 Адаптация: 🛡️ Закрытие EEV +15 для защиты";
        return;
    }
    // if (max_sh_before_drop > 0) {
    //     // Новая уставка = максимум перед падением - 1°C
    //     float new_target = max_sh_before_drop - 0.2f; // - 1.0f;
        
    //     adaptive.SH_opt = calculateBaseTargetSH(new_target, (float)sensors.compressor_rpm);

    //     output.status_message += ", новая база=" + String(adaptive.SH_opt, 1) + "°C";
    //     Serial.println("🔄 Новая уставка: max_SH=" + String(max_sh_before_drop, 1) + 
    //                     "°C, новая база=" + String(adaptive.SH_opt, 1) + "°C");
        
    //     // Сброс для следующего цикла
    //     max_sh_before_drop = 0;
    // }

    // float current_sh = getCurrentSuperheat(sensors);
    // // Простая логика:
    // if (sh_rate < -0.04f) { // -0.02f Падает >1.2°C/мин
    //     output.eev_correction = 5; // Закрываем
    // } 

        current_state = EevState::STABILIZING;
        state_start_time = millis();    
}

// Сброс адаптивных настроек (вызывается извне при изменении нагрузки)
void EEVController::resetAdaptiveSettings(float outdoor_temp) {
    // 1. Рассчитываем погодный коэффициент
    float weather_factor = calculateWeatherFactor(outdoor_temp);
    
    // 2. Устанавливаем стартовую уставку: SH_min + (SH_max - SH_min) * weather_factor
    float SH_wf = config.min_superheat + (config.max_superheat - config.min_superheat) * weather_factor;

    setTargetSuperheat(SH_wf);
    
    Serial.println("🔄 Сброс адаптивной уставки: " + String(SH_wf, 1) + "°C (weather factor: " + String(weather_factor, 2) + ")");
}

bool EEVController::checkSafety(const SensorData& sensors, ControlOutput& output) {

        // Игнорировать проверки в нерабочих состояниях
    if (current_state == EevState::IDLE || 
        current_state == EevState::FAULT || 
        current_state == EevState::SAFETY_HOLD ) {
        // current_state == EevState::DEFROST) {
        return false;
    }
    
    // Игнорировать первые 120 секунд после перехода в STARTUP
    if (current_state == EevState::STARTUP) {
        unsigned long startup_time = millis() - system_start_time;
        if (startup_time < 120000) {
            return false; // Игнорировать проверки первые 120 секунд
        }
    }

    // Во время оттайки SH (T2-T4) часто ведет себя нестабильно из-за смены режима/фаз.
    // Чтобы не прерывать оттайку "критическим SH", отключаем SH-based триггеры safety.
    const bool in_defrost = sensors.defrost_mode || (current_state == EevState::DEFROST);
    if (in_defrost) {
        tracking_max_sh = false;
        max_sh_before_drop = 0;
    }

    float current_sh = getCurrentSuperheat(sensors);

    // 4. Экстренная авария по абсолютному значению
    if (!in_defrost) {
        if (current_sh <= 2.0f) {
            output.status_message = "⚠️ Критический SH: " + String(current_sh, 1) + "°C";
            return true;
        }

        // 1. Расчет скорости изменения SH
        // 2. Предсказание на 60 секунды вперед
        float sh_rate, predicted_sh;
        monitorSHRate(current_sh, &sh_rate, &predicted_sh);
        
        // @todo с максимумом перед падениемполусается не очень из-за перегрева
        // как вариант брать пониженное и в адаптации к нему приходить
        // Начинаем отслеживать максимум при нормальной скорости
        if (sh_rate > -0.02f && !tracking_max_sh) { // SH стабилен или растет
            tracking_max_sh = true;
            max_sh_before_drop = current_sh;
        }
        
        // Обновляем максимум если SH растет
        if (tracking_max_sh && current_sh > max_sh_before_drop) {
            max_sh_before_drop = current_sh;
        }
        
        // Сбрасываем отслеживание при начале падения
        if (sh_rate < -0.05f) { // Начало падения
            tracking_max_sh = false;
        }

        // 3. Авария по скорости - переход в режим адаптации
        // а) Падает быстро И предсказание опасно
        // б) Или уже опасно низкий
        if (sh_rate < -0.05f && predicted_sh < 0.0f) { // < 3.0f
            output.status_message = "⚠️ Опасная тенденция SH: " + 
                                    String(current_sh, 1) + "°C → " + 
                                    String(predicted_sh, 1) + "°C через 60 сек";

            if (max_sh_before_drop > 0) {
                // Новая уставка = максимум перед падением - 10%
                float new_target = max_sh_before_drop * 0.8f; 
                
                adaptive.SH_opt = calculateBaseTargetSH(new_target, sensors);

                output.status_message += ", новая база=" + String(adaptive.SH_opt, 1) + "°C";
                Serial.println("✅🔄 Новая уставка: max_SH=" + String(max_sh_before_drop, 1) + 
                                "°C, новая база=" + String(adaptive.SH_opt, 1) + "°C");
                
                // Сброс для следующего цикла
                max_sh_before_drop = 0;

            }
            //  else { // это путь через прикрытие на 15 и стабилизацию. по максимальному суперперегреву (выше) надо тестить. ещё в разработке
                if (current_state != EevState::ADAPTING &&
                    current_state != EevState::STABILIZING
                ) {
                    Serial.println("🔄 Переход в режим адаптации SH");
                    current_state = EevState::ADAPTING;
                    state_start_time = millis();
                }
            // }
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
    // 7. Проверка тренда температуры конденсатора
    static float prev_condenser_temp = 0;
    static unsigned long prev_condenser_time = 0;

    if (prev_condenser_time > 0 && millis() - prev_condenser_time > 1000) {
        float dt = (millis() - prev_condenser_time) / 1000.0f;
        float cond_rate = (sensors.condenser_temp - prev_condenser_temp) / dt;
        
        if (cond_rate > 0.01f && sensors.condenser_temp > 40.0f) {

            if (current_state != EevState::ADAPTING &&
                current_state != EevState::STABILIZING
             ) {
                current_state = EevState::ADAPTING;
                state_start_time = millis();
                
                // Снижаем уставку SH для снижения нагрузки
                adaptive.SH_opt = adaptive.SH_opt - 0.5f;
                
                output.status_message = "🔄 Адаптация: быстрый рост Tконд " + 
                                      String(cond_rate * 60, 1) + "°C/мин";
                Serial.println("🔥 Tконд быстро растет: " + String(sensors.condenser_temp, 1) + 
                             "°C, скорость: " + String(cond_rate * 60, 1) + "°C/мин");
            
            return true;
            }
        }
        
        prev_condenser_temp = sensors.condenser_temp;
        prev_condenser_time = millis();
    }
    else if (prev_condenser_time == 0) {
        prev_condenser_temp = sensors.condenser_temp;
        prev_condenser_time = millis();
    }
    
    return false;
}

// Обработка аварийной ситуации 
void EEVController::handleSafety(const SensorData& sensors, ControlOutput& output) {
    output.adaptive_target_sh = adaptive.SH_opt;
    
    // @todo может стоит заменить на точное значение = 250 вместо перемещения +50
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
    current_state = EevState::SAFETY_HOLD;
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
        current_state = EevState::RUNNING;
        state_start_time = millis();
        
        output.status_message = "🔄 Выход из SAFETY_HOLD → RUNNING";
        Serial.println("🔄 EEV: Выход из SAFETY_HOLD → RUNNING");
 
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

// // Применение PID регулирования (обновлено для работы с адаптивной уставкой)
// void EEVController::applyPID(const SensorData& sensors, ControlOutput& output) {
//     float current_sh = sensors.evaporator_out - sensors.refrigerant_out;
//     // @todo Фильтрация входного сигнала
//     // Экспоненциальное сглаживание перегрева
//     // static float filtered_superheat = 0.7 * filtered_superheat + 0.3 * current_sh;
//     // Используем filtered_superheat в ПИД вместо raw значения
    
//     float current_target = getCurrentTargetSH(sensors);
//     pid_superheat.setpoint = current_target;

//     // ============ ИСПОЛЬЗУЕМ GyverPID ============
//     // 1. Установить текущее значение
//     pid_superheat.input = current_sh; // filtered_superheat; //current_sh;
    
//     // 2. Получить результат (уже ограниченный)
//     float pid_output = pid_superheat.getResult();
//     static float pid_remainder = 0;
//      // Добавляем новый выход к остатку
//     pid_remainder += pid_output;
    
//     // Извлекаем целую часть
//     int correction = (int)pid_remainder; // Без округления, берем целую часть
    
//     // Оставляем дробную часть для следующего цикла
//     pid_remainder -= (float)correction;
//     // // 3. Преобразовать в целое (округление)
//     // int correction = (int)round(pid_output);
    
//     // 4. Проверить минимальный шаг
//     if (abs(correction) >= 1) {
//         output.eev_correction = correction;
//         output.status_message = "PID: SH=" + String(current_sh, 1) + 
//                                 "°C, корр=" + String(correction) +
//                                 " (цель=" + String(pid_superheat.setpoint, 1) + "°C)";
        
//         // Логирование
//         float factor = calculateRPMFactor(sensors.compressor_rpm);
//         Serial.print("PID: SH="); Serial.print(current_sh, 1);
//         Serial.print("°, цель="); Serial.print(pid_superheat.setpoint, 1);
//         Serial.print("° (база="); Serial.print(adaptive.SH_opt, 1);
//         Serial.print("°, RPM="); Serial.print(sensors.compressor_rpm);
//         Serial.print("Гц, коэф="); Serial.print(factor, 2);
//         Serial.print("), корр="); Serial.println(correction);
//         Serial.print(", eev="); Serial.print(current_eev_position);
//         Serial.print("→"); Serial.print(current_eev_position + correction);
        
//     } else {
//         output.status_message = "PID: стабильно SH=" + String(current_sh, 1) + "°C" +  
//                                 " (цель=" + String(pid_superheat.setpoint, 1) + "°C)";
//     }
    
//     // Дополнительная коррекция при низких оборотах компрессора
//     // if (sensors.compressor_rpm <= 45 && sensors.mode == 1) {
//     //     output.eev_correction += 2; // Закрываем EEV
//     //     output.status_message += " (низкие RPM)";
//     // }
// }

// ============ КАСКАДНОЕ ПИД РЕГУЛИРОВАНИЕ ============
// Внешний контур: температура → уставка SH
// Внутренний контур: SH → положение EEV
void EEVController::applyPID(const SensorData& sensors, ControlOutput& output) {
    float current_sh = sensors.evaporator_out - sensors.refrigerant_out;
    
     
    // 2. РАСЧЕТ КОНЕЧНОЙ УСТАВКИ SH
    // Базовая уставка (с учетом оборотов и вентиляции)
    float base_target_sh = getCurrentTargetSH(sensors);
    // float temp_correction = 0;
    // if (abs(base_target_sh - current_sh) <= 0.2) {   
        // 1. ВНЕШНИЙ КОНТУР: коррекция уставки SH на основе температуры
      float  temp_correction = calculateTemperatureCorrection(sensors);
    // }
    // Корректируем уставку температурной поправкой
    float adjusted_target_sh = base_target_sh + temp_correction;
    
    // Ограничения для безопасности
    adjusted_target_sh = constrain(adjusted_target_sh, 
                                   config.min_superheat, // + 0.5f, // Минимум +0.5°C запаса
                                   config.max_superheat);
    Serial.print(adjusted_target_sh); Serial.print(" = "); Serial.print(base_target_sh); Serial.print(" + "); Serial.println(temp_correction);
    // 3. УСТАНАВЛИВАЕМ УСТАВКУ ДЛЯ ВНУТРЕННЕГО КОНТУРА
    pid_superheat.setpoint = adjusted_target_sh;
    
    // 4. ВНУТРЕННИЙ КОНТУР: ПИД для SH → EEV
    pid_superheat.input = current_sh;
    float pid_output = pid_superheat.getResult();
    
    // 5. НАКОПЛЕНИЕ ДРОБНОЙ ЧАСТИ ДЛЯ ПЛАВНОСТИ
    static float pid_remainder = 0;
    pid_remainder += pid_output;
    int correction = (int)pid_remainder;
    pid_remainder -= (float)correction;
    
    // 6. ПРИМЕНЕНИЕ КОРРЕКЦИИ
    if (abs(correction) >= 1) {
        output.eev_correction = correction;
        
        // Формируем информативное статусное сообщение
        if (abs(temp_correction) > 0.1f) {
            output.status_message = "PID+T: SH=" + String(current_sh, 1) + 
                                   "°C→" + String(adjusted_target_sh, 1) + 
                                   "°C (Tкорр: " + String(temp_correction, 1) + 
                                   "°C), EEV=" + String(correction);
        } else {
            output.status_message = "PID: SH=" + String(current_sh, 1) + 
                                   "°C→" + String(adjusted_target_sh, 1) + 
                                   "°C, EEV=" + String(correction);
        }
        
        // Добавляем информацию о температуре
        output.status_message += ", T=" + String(sensors.supply_air, 1) + 
                               "°C/цель=" + String(sensors.target_temp, 1) + "°C";
        
        // 7. ЛОГИРОВАНИЕ (не чаще чем раз в 10 секунд)
        static unsigned long last_log = 0;
        if (millis() - last_log > 10000) {
            last_log = millis();
            
            Serial.print("🎯 PID: SH="); Serial.print(current_sh, 1);
            Serial.print("→"); Serial.print(adjusted_target_sh, 1);
            Serial.print("°C, EEV="); Serial.print(correction);
            Serial.print(", T="); Serial.print(sensors.supply_air, 1);
            Serial.print("°C, цель="); Serial.print(sensors.target_temp, 1);
            Serial.print("°C, RPM="); Serial.print(sensors.compressor_rpm);
            Serial.println("Гц");
            
            if (abs(temp_correction) > 0.1f) {
                Serial.println("   📊 Темп.коррекция: +" + String(temp_correction, 1) + "°C");
            }
        }
    } else {
        // Система стабильна - нет коррекции
        output.status_message = "Стабильно: SH=" + String(current_sh, 1) + 
                               "°C, T=" + String(sensors.supply_air, 1) + 
                               "°C/цель=" + String(sensors.target_temp, 1) + "°C";
    }
}

// Установка значений нагрузки (вызывается из основного кода)
void EEVController::setLoadValues(float airflow_percent, int compressor_rpm, float delta_T) {
    // Сохраняем для будущих вычислений
    // Пока просто логируем, в будущем можно использовать для расчета коэффициента нагрузки
    adaptive.previous_load = (airflow_percent + compressor_rpm / 10.0f) / 2.0f;
}

//  Конфигурационные методы
void EEVController::setTargetSuperheat(float sh) {
    sh = constrain(sh, 4.0f, 15.0f);
    // config.target_superheat; не изменяем, хотя это противоречит архитектуре интерфейса
    adaptive.SH_opt = sh;
    pid_superheat.setpoint = sh; // Обновить PID 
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
    pid_superheat.Kp = kp;
    pid_superheat.Ki = ki;
    pid_superheat.Kd = kd;
}

// Методы управления состоянием (добавлен resetToIdle)
EevState EEVController::getState() const {
    return current_state;
}

void EEVController::resetToIdle() {
    current_state = EevState::IDLE;
    state_start_time = millis();
    current_eev_position = config.idle_eev_position;
    
    // Сбрасываем анализатор тренда
    resetTrendAnalyzer();
    
    // Сброс интегралов PID
    // pid_superheat.integral = 0.0f;
    // pid_condenser.integral = 0.0f;
}

void EEVController::forceState(EevState new_state) {
#if FF_S4_EEV_SERVICE
    // Guard (S4): не прерывать defrost принудительными переходами.
    // При выходе из DEFROST — дождаться update() по defrost_mode.
    if (current_state == EevState::DEFROST && new_state != EevState::DEFROST) {
        Serial.println("forceState blocked: EEV in DEFROST");
        return;
    }
#endif
    current_state = new_state;
    state_start_time = millis();
}

// Геттеры
int EEVController::getCurrentEEVPosition() const {
    return current_eev_position;
}

float EEVController::getAdaptiveTargetSH() const {
    return pid_superheat.setpoint; //adaptive.SH_opt;
}

float EEVController::getCurrentSuperheat(const SensorData& sensors) const {
    return sensors.evaporator_out - sensors.refrigerant_out;
}

// Расчет текущего суперперегрева
void EEVController::calculateSuperheat(const SensorData& sensors, float& sh) const {
    sh = sensors.evaporator_out - sensors.refrigerant_out;
}

// ============ ВНЕШНИЙ ТЕМПЕРАТУРНЫЙ КОНТУР ============
// Корректирует уставку SH на основе ошибки температуры
// Работает только когда компрессор на минимуме оборотов
float EEVController::calculateTemperatureCorrection(const SensorData& sensors) {
    // Рассчитываем ошибку температуры для НАГРЕВА
    float temp_error = sensors.target_temp - sensors.supply_air;
    
    // Внешний контур работает ТОЛЬКО если:
    // 1. Компрессор на минимальных оборотах (не может снизиться)
    // 2. Система работает достаточно долго (> 5 минут)
    unsigned long system_runtime = millis() - system_start_time;
    
    if (sensors.compressor_rpm <= 45 && system_runtime > 300000) {
        // Обновляем внешний PID
        pid_temperature.input = temp_error;
        float correction = pid_temperature.getResult();
        
        // Логируем работу внешнего контура только при значительных коррекциях
        static unsigned long last_log = 0;
        if (abs(correction) > 0.2f && millis() - last_log > 30000) {
            last_log = millis();
            Serial.println("🌡️ Темп.контур: T=" + String(sensors.supply_air, 1) + 
                          "°C, цель=" + String(sensors.target_temp, 1) +
                          "°C, ошибка=" + String(temp_error, 1) + 
                          "°C, корр_SH=" + String(correction, 2) + "°C");
        }
        
        return correction;
    } 
    
    // Если компрессор может менять обороты или система не стабилизировалась,
    // плавно сбрасываем интеграл (чтобы не "запоминать" старые ошибки)
    pid_temperature.integral = 0.00f;
    return 0;
}


bool EEVController::isCompressorAllowedToChange(const SensorData& sensors) const {
    // В IDLE и SAFETY_HOLD изменения компрессора не разрешены
    if (
        // current_state == EevState::IDLE || 
        current_state == EevState::SAFETY_HOLD ||
        current_state == EevState::ADAPTING ||
        current_state == EevState::STABILIZING ||
        current_state == EevState::FAULT) {
        return false;
    }
    // @todo включить после тестов
    // if (current_state == EevState::RUNNING ) {
    //     // Проверка времени с последней коррекции EEV
    //     if (millis() - last_correction_time < config.compressor_delay * 1000) {
    //         return false;
    //     }
    // }
    
    return true;
}

// Расчет коэффициента от оборотов компрессора
float EEVController::calculateRPMFactor(float compressor_rpm) {
    static float filtered_rpm = compressor_rpm;
    
    // Фильтр от дребезга (±3 Гц)
    if (abs(compressor_rpm - filtered_rpm) > 1.0f) {
        filtered_rpm = compressor_rpm;
    }
    
    // Базовые обороты = 45 Гц
    float base_rpm = 45.0f;
    
    // Коэффициент: +2% на каждый Гц выше базовых
    float factor = 1.0f + (filtered_rpm - base_rpm) * 0.005f; // 0.5%
    
    // Ограничения: 1.0 - 1.5
    return constrain(factor, 1.0f, 1.5f);
}

// Получение текущей уставки с учетом оборотов
// float EEVController::getCurrentTargetSH(float base_sh, const SensorData& sensors) {
//     // Коэффициент от оборотов компрессора
//     float rpm_factor = calculateRPMFactor(sensors.compressor_rpm);
    
//     // Базовая SH от вентиляции (если используется)
//     float vent_sh = calculateSHFromVentilation(sensors.ventilation_percent);
    
//     // Объединение: берем минимум из всех уставок для безопасности
//     float target_sh = min(
//         base_sh * rpm_factor,           // От адаптации и оборотов
//         vent_sh                         // От вентиляции
//     );
    
//     // Ограничить разумными пределами
//     return constrain(target_sh, config.min_superheat, 15.0f);
// }

float EEVController::getCurrentTargetSH(const SensorData& sensors) {
    // 1. Влияние оборотов
    float rpm_factor = calculateRPMFactor(sensors.compressor_rpm);
    float sh_with_rpm = adaptive.SH_opt * rpm_factor;
    
    // 2. Влияние вентиляции
    float target_SH = sh_with_rpm - 0.125f * sensors.ventilation_percent;
    
    // Ограничения
    target_SH = max(target_SH, config.min_superheat);
    target_SH = min(target_SH, config.max_superheat);
    
    return target_SH;
}

// Расчет базовой уставки (для 45 Гц) из максимального SH
// float EEVController::calculateBaseTargetSH(float mix_sh, float current_rpm) {
//     // Безопасный запас: sh - 1°C
//     float base_target = mix_sh; // - 1.0f;
    
//     // Приводим к базовым оборотам (45 Гц)
//     if (current_rpm > 45.0f) {
//         float factor = calculateRPMFactor(current_rpm);
//         base_target /= factor; // Убираем влияние повышенных оборотов
//     }
    
//     // Нижний предел: min_superheat + 0.5°C
//     return max(base_target, config.min_superheat + 0.5f);
// }

float EEVController::calculateBaseTargetSH(float current_SH, const SensorData& sensors) {
    // 1. Влияние вентиляции (добавляем назад)
    float sh_without_vent = current_SH + 0.125f * sensors.ventilation_percent;
    
    // 2. Влияние оборотов (убираем)
    float rpm_factor = 1;
    if (sensors.compressor_rpm > 45.0f) {
        rpm_factor = calculateRPMFactor(sensors.compressor_rpm);
    }
    float true_base_SH = sh_without_vent / rpm_factor;
    
    // Ограничения
    return max(true_base_SH, config.min_superheat + 0.5f);
}

// метод расчета SH от вентиляции
float EEVController::calculateSHFromVentilation(float ventilation_percent) {
    // Формула: SH = -0.125 * X + 13.625
    float sh = -0.125f * ventilation_percent + 13.625f;
    return constrain(sh, config.min_superheat, 15.0f);
}

// Мониторинг скорости изменения SH
// float EEVController::monitorSHRate(float current_sh, float* sh_rate_out, float* predicted_sh_out) {
//     static float prev_sh = 0;
//     static unsigned long prev_time = 0;
//     static float sh_rate = 0;
//     static float predicted_sh = 0;
    
//     unsigned long now = millis();
    
//     if (prev_time > 0 && now - prev_time > 5000) { // Минимум 5сек
//         float dt = (now - prev_time) / 1000.0f;
//         sh_rate = (current_sh - prev_sh) / dt;
        
//         // Предсказание на 60 секунд вперед
//         predicted_sh = current_sh + sh_rate * 60.0f;
        
//         prev_sh = current_sh;
//         prev_time = now;
//     }
//     else if (prev_time == 0) {
//         prev_sh = current_sh;
//         prev_time = now;
//     }
    
//     // Возвращаем значения через указатели если нужно
//     if (sh_rate_out) *sh_rate_out = sh_rate;
//     if (predicted_sh_out) *predicted_sh_out = predicted_sh;
    
//     return sh_rate; // Основной возврат - скорость
// }

// Мониторинг скорости изменения SH с использованием анализатора тренда
float EEVController::monitorSHRate(float current_sh, float* sh_rate_out, float* predicted_sh_out) {
    unsigned long now = millis();
    
    // Обновляем тренд каждые 5 секунд или при первом вызове
    if (now - last_trend_update >= TREND_UPDATE_INTERVAL_MS || last_trend_update == 0) {
        trend_analyzer.addPoint(current_sh, now);
        last_trend_update = now;
        
        // Рассчитываем тренд
        float slope, intercept, predicted;
        if (trend_analyzer.calculateTrend(slope, intercept, predicted)) {
            last_trend_slope = slope;
            last_prediction = predicted;
            
            // Логирование для отладки
            static unsigned long last_log = 0;
            if (now - last_log > 5000) { // Логируем каждые 5 сек
                last_log = now;
                Serial.print("📈 Тренд SH: ");
                Serial.print(last_trend_slope, 3);
                Serial.print(" °C/мин, предсказание: ");
                Serial.print(last_prediction, 1);
                Serial.print("°C, точек: ");
                Serial.println(trend_analyzer.getWindowSize());
            }
        }
    }
    
    // Возвращаем значения через указатели если нужно
    if (sh_rate_out) *sh_rate_out = last_trend_slope;
    if (predicted_sh_out) *predicted_sh_out = last_prediction;
    
    return last_trend_slope;
}

// Добавляем метод для сброса анализатора тренда
void EEVController::resetTrendAnalyzer() {
    trend_analyzer.clear();
    last_trend_slope = 0;
    last_prediction = 0;
    last_trend_update = 0;
}