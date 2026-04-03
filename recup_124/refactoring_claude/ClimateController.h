// ClimateController.h
// Комплексная система управления климатом верхнего уровня
// Координирует: температуру, влажность, CO2, качество воздуха
#ifndef CLIMATE_CONTROLLER_H
#define CLIMATE_CONTROLLER_H

#include <Arduino.h>

// Режимы работы климат-контроллера
enum ClimateMode {
    CLIMATE_OFF,          // Выключен
    CLIMATE_COMFORT,      // Комфорт (баланс всех параметров)
    CLIMATE_ECO,          // Эко (минимальное энергопотребление)
    CLIMATE_SLEEP,        // Сон (тихий режим, ночь)
    CLIMATE_BOOST,        // Буст (максимальная вентиляция)
    CLIMATE_CUSTOM        // Пользовательский
};

// Приоритеты параметров
enum ControlPriority {
    PRIORITY_TEMPERATURE,  // Температура важнее всего
    PRIORITY_HUMIDITY,     // Влажность важнее всего
    PRIORITY_CO2,          // CO2 важнее всего
    PRIORITY_BALANCED      // Сбалансированный режим
};

// Структура климатических данных
struct ClimateData {
    // Температура
    float temp_inside;
    float temp_outside;
    float temp_target;
    
    // Влажность
    float humidity_inside;
    float humidity_outside;
    float humidity_target_min;
    float humidity_target_max;
    float abs_humidity_inside;
    float abs_humidity_outside;
    
    // Качество воздуха
    float co2_ppm;
    float co2_target_max;
    float voc_index;      // VOC индекс (летучие органические соединения)
    float pm25;           // Частицы PM2.5
    
    // Состояние системы
    float airflow_current;
    int compressor_hz;
    bool heating_active;
    bool cooling_active;
    bool defrost_active;
    
    // Внешние условия
    float outdoor_enthalpy;  // Энтальпия наружного воздуха
    bool free_cooling_available;
    
    // Валидность данных
    bool temp_valid;
    bool humidity_valid;
    bool co2_valid;
    bool voc_valid;
};

// Структура решений контроллера
struct ClimateDecision {
    // Целевые значения
    int target_airflow_percent;
    int target_compressor_hz;
    float target_supply_temp;
    
    // Режимы
    bool enable_heating;
    bool enable_cooling;
    bool enable_economizer;  // Использование наружного воздуха
    bool enable_recirculation;
    
    // Приоритет действия
    String primary_action;   // "heating", "cooling", "ventilation", "dehumidification"
    String reason;           // Причина решения
    float urgency;           // 0.0-1.0 срочность действия
};

class ClimateController {
private:
    ClimateMode current_mode;
    ControlPriority priority;
    
    ClimateData data;
    ClimateDecision decision;
    
    // Уставки для разных режимов
    struct ModeSettings {
        float temp_target;
        float temp_hysteresis;
        float humidity_min;
        float humidity_max;
        float co2_max;
        int airflow_min;
        int airflow_max;
        int noise_limit;  // Максимальный уровень шума (% вентиляторов)
    };
    
    ModeSettings mode_settings[5]; // Для каждого режима
    
    // Весовые коэффициенты для принятия решений
    struct Weights {
        float temperature;
        float humidity;
        float co2;
        float voc;
        float energy;
    };
    
    Weights weights;
    
    // Таймеры и счетчики
    unsigned long last_decision_time;
    unsigned long last_mode_change_time;
    static const unsigned long MIN_DECISION_INTERVAL = 10000; // 10 секунд
    static const unsigned long MIN_MODE_CHANGE_INTERVAL = 60000; // 1 минута
    
    // Статистика
    int mode_changes_count;
    unsigned long total_runtime[5]; // Для каждого режима
    unsigned long mode_start_time;
    
    // История для сглаживания решений
    static const int HISTORY_SIZE = 6;
    float temp_history[HISTORY_SIZE];
    float humidity_history[HISTORY_SIZE];
    float co2_history[HISTORY_SIZE];
    int history_index;
    bool history_full;
    
public:
    // Конструктор
    ClimateController() {
        current_mode = CLIMATE_COMFORT;
        priority = PRIORITY_BALANCED;
        
        last_decision_time = 0;
        last_mode_change_time = 0;
        mode_changes_count = 0;
        mode_start_time = 0;
        
        history_index = 0;
        history_full = false;
        
        for (int i = 0; i < 5; i++) {
            total_runtime[i] = 0;
        }
        
        for (int i = 0; i < HISTORY_SIZE; i++) {
            temp_history[i] = 0;
            humidity_history[i] = 0;
            co2_history[i] = 0;
        }
        
        // Инициализация уставок режимов
        initializeModeSettings();
        
        // Инициализация весов
        updateWeights();
    }
    
    // Инициализация настроек режимов
    void initializeModeSettings() {
        // COMFORT - комфортный режим
        mode_settings[CLIMATE_COMFORT] = {
            22.0f,  // temp_target
            0.5f,   // temp_hysteresis
            40.0f,  // humidity_min
            60.0f,  // humidity_max
            800.0f, // co2_max
            30,     // airflow_min
            80,     // airflow_max
            70      // noise_limit
        };
        
        // ECO - экономичный режим
        mode_settings[CLIMATE_ECO] = {
            20.0f,  // temp_target (зимой), 25°C (летом)
            1.0f,   // temp_hysteresis
            35.0f,  // humidity_min
            65.0f,  // humidity_max
            1000.0f,// co2_max
            25,     // airflow_min
            60,     // airflow_max
            50      // noise_limit
        };
        
        // SLEEP - режим сна
        mode_settings[CLIMATE_SLEEP] = {
            20.0f,  // temp_target
            1.0f,   // temp_hysteresis
            40.0f,  // humidity_min
            60.0f,  // humidity_max
            900.0f, // co2_max
            25,     // airflow_min
            40,     // airflow_max (ТИХО!)
            30      // noise_limit (ОЧЕНЬ ТИХО!)
        };
        
        // BOOST - режим буста
        mode_settings[CLIMATE_BOOST] = {
            22.0f,  // temp_target
            0.5f,   // temp_hysteresis
            40.0f,  // humidity_min
            60.0f,  // humidity_max
            600.0f, // co2_max
            60,     // airflow_min
            100,    // airflow_max
            100     // noise_limit (не важен)
        };
        
        // CUSTOM - пользовательский (копируем comfort)
        mode_settings[CLIMATE_CUSTOM] = mode_settings[CLIMATE_COMFORT];
    }
    
    // Обновление весовых коэффициентов на основе режима
    void updateWeights() {
        switch(current_mode) {
            case CLIMATE_COMFORT:
                weights = {1.0f, 0.8f, 0.7f, 0.5f, 0.3f}; // temp, hum, co2, voc, energy
                break;
            case CLIMATE_ECO:
                weights = {0.7f, 0.5f, 0.6f, 0.4f, 1.0f}; // энергия важнее
                break;
            case CLIMATE_SLEEP:
                weights = {0.8f, 0.7f, 0.6f, 0.5f, 0.5f}; // тишина важна
                break;
            case CLIMATE_BOOST:
                weights = {0.8f, 1.0f, 1.0f, 1.0f, 0.1f}; // энергия не важна
                break;
            default:
                weights = {1.0f, 0.8f, 0.7f, 0.5f, 0.5f};
        }
    }
    
    // Установка режима работы
    void setMode(ClimateMode mode) {
        if (mode == current_mode) return;
        
        // Проверка минимального интервала
        if ((millis() - last_mode_change_time) < MIN_MODE_CHANGE_INTERVAL) {
            Serial.println("⚠️ Слишком частая смена режима");
            return;
        }
        
        // Сохраняем время работы предыдущего режима
        if (mode_start_time > 0) {
            total_runtime[current_mode] += (millis() - mode_start_time);
        }
        
        current_mode = mode;
        last_mode_change_time = millis();
        mode_start_time = millis();
        mode_changes_count++;
        
        // Обновляем веса
        updateWeights();
        
        Serial.println("🎛️ Режим изменен: " + getModeNameRu());
    }
    
    // Обновление данных датчиков
    void updateSensorData(const ClimateData& new_data) {
        data = new_data;
        
        // Добавляем в историю
        if (data.temp_valid) {
            temp_history[history_index] = data.temp_inside;
        }
        if (data.humidity_valid) {
            humidity_history[history_index] = data.humidity_inside;
        }
        if (data.co2_valid) {
            co2_history[history_index] = data.co2_ppm;
        }
        
        history_index = (history_index + 1) % HISTORY_SIZE;
        if (history_index == 0) history_full = true;
    }
    
    // Основная функция принятия решения
    ClimateDecision makeDecision() {
        // Проверка минимального интервала
        if ((millis() - last_decision_time) < MIN_DECISION_INTERVAL) {
            return decision; // Возвращаем предыдущее решение
        }
        
        last_decision_time = millis();
        
        // Сброс решения
        decision = ClimateDecision();
        decision.urgency = 0.0f;
        
        // Получаем текущие уставки
        ModeSettings& settings = mode_settings[current_mode];
        
        // Обновляем целевую температуру в data
        data.temp_target = settings.temp_target;
        data.humidity_target_min = settings.humidity_min;
        data.humidity_target_max = settings.humidity_max;
        data.co2_target_max = settings.co2_max;
        
        // 1. Анализ температуры
        float temp_score = analyzeTemperature(settings);
        
        // 2. Анализ влажности
        float humidity_score = analyzeHumidity(settings);
        
        // 3. Анализ CO2
        float co2_score = analyzeCO2(settings);
        
        // 4. Анализ VOC
        float voc_score = analyzeVOC(settings);
        
        // 5. Взвешенная оценка
        float total_score = 
            temp_score * weights.temperature +
            humidity_score * weights.humidity +
            co2_score * weights.co2 +
            voc_score * weights.voc;
        
        decision.urgency = constrain(total_score, 0.0f, 1.0f);
        
        // 6. Принятие решения по приоритету
        decideActions(settings);
        
        // 7. Применение ограничений режима
        applyModeLimits(settings);
        
        return decision;
    }
    
    // Анализ температуры
    float analyzeTemperature(ModeSettings& settings) {
        if (!data.temp_valid) return 0.0f;
        
        float error = data.temp_inside - settings.temp_target;
        float abs_error = abs(error);
        
        // Нормализуем ошибку (0-1)
        float score = constrain(abs_error / 5.0f, 0.0f, 1.0f);
        
        // Определяем нужно ли отопление или охлаждение
        if (error < -settings.temp_hysteresis) {
            // Холодно - нужен нагрев
            decision.enable_heating = true;
            decision.enable_cooling = false;
            
            // Расчет целевых оборотов компрессора
            int hz = map(abs_error * 10, 0, 50, 20, 80);
            decision.target_compressor_hz = constrain(hz, 20, 90);
            
            if (decision.primary_action.length() == 0) {
                decision.primary_action = "heating";
                decision.reason = "Температура " + String(data.temp_inside, 1) + 
                                 "°C < " + String(settings.temp_target, 1) + "°C";
            }
        }
        else if (error > settings.temp_hysteresis) {
            // Жарко - нужно охлаждение
            decision.enable_cooling = true;
            decision.enable_heating = false;
            
            // Проверяем возможность free cooling
            if (data.temp_outside < data.temp_inside - 2.0f) {
                decision.enable_economizer = true;
                decision.target_airflow_percent = 80;
                
                if (decision.primary_action.length() == 0) {
                    decision.primary_action = "free_cooling";
                    decision.reason = "Free cooling (наружка " + 
                                    String(data.temp_outside, 1) + "°C)";
                }
            } else {
                int hz = map(abs_error * 10, 0, 50, 20, 80);
                decision.target_compressor_hz = constrain(hz, 20, 90);
                
                if (decision.primary_action.length() == 0) {
                    decision.primary_action = "cooling";
                    decision.reason = "Температура " + String(data.temp_inside, 1) + 
                                     "°C > " + String(settings.temp_target, 1) + "°C";
                }
            }
        }
        
        return score;
    }
    
    // Анализ влажности
    float analyzeHumidity(ModeSettings& settings) {
        if (!data.humidity_valid) return 0.0f;
        
        float score = 0.0f;
        
        if (data.humidity_inside < settings.humidity_min) {
            // Слишком сухо
            score = (settings.humidity_min - data.humidity_inside) / 20.0f;
            
            // Нужно увлажнение - используем наружный воздух если он влажнее
            if (data.humidity_outside > data.humidity_inside + 5.0f) {
                decision.target_airflow_percent = constrain(
                    decision.target_airflow_percent + 20, 
                    settings.airflow_min, 
                    settings.airflow_max
                );
                
                if (decision.primary_action.length() == 0 || score > 0.5f) {
                    decision.primary_action = "humidification";
                    decision.reason = "Влажность " + String(data.humidity_inside, 0) + 
                                     "% < " + String(settings.humidity_min, 0) + "%";
                }
            }
        }
        else if (data.humidity_inside > settings.humidity_max) {
            // Слишком влажно
            score = (data.humidity_inside - settings.humidity_max) / 20.0f;
            
            // Нужно осушение - увеличиваем вентиляцию
            decision.target_airflow_percent = constrain(
                decision.target_airflow_percent + 30,
                settings.airflow_min,
                settings.airflow_max
            );
            
            if (decision.primary_action.length() == 0 || score > 0.5f) {
                decision.primary_action = "dehumidification";
                decision.reason = "Влажность " + String(data.humidity_inside, 0) + 
                                 "% > " + String(settings.humidity_max, 0) + "%";
            }
        }
        
        return constrain(score, 0.0f, 1.0f);
    }
    
    // Анализ CO2
    float analyzeCO2(ModeSettings& settings) {
        if (!data.co2_valid) return 0.0f;
        
        if (data.co2_ppm > settings.co2_max) {
            float excess = data.co2_ppm - settings.co2_max;
            float score = constrain(excess / 500.0f, 0.0f, 1.0f);
            
            // Критический уровень CO2 - максимальная вентиляция!
            if (data.co2_ppm > 1200.0f) {
                decision.target_airflow_percent = settings.airflow_max;
                decision.primary_action = "ventilation_urgent";
                decision.reason = "КРИТИЧЕСКИЙ CO2: " + String(data.co2_ppm, 0) + " ppm!";
                return 1.0f;
            }
            
            // Высокий CO2 - увеличиваем вентиляцию
            int increase = map(excess, 0, 400, 20, 50);
            decision.target_airflow_percent = constrain(
                decision.target_airflow_percent + increase,
                settings.airflow_min,
                settings.airflow_max
            );
            
            if (decision.primary_action.length() == 0 || score > 0.6f) {
                decision.primary_action = "ventilation";
                decision.reason = "CO2 " + String(data.co2_ppm, 0) + 
                                 " ppm > " + String(settings.co2_max, 0) + " ppm";
            }
            
            return score;
        }
        
        // CO2 в норме - можно снизить вентиляцию для экономии
        if (data.co2_ppm < settings.co2_max * 0.7f) {
            decision.target_airflow_percent = constrain(
                decision.target_airflow_percent - 10,
                settings.airflow_min,
                settings.airflow_max
            );
        }
        
        return 0.0f;
    }
    
    // Анализ VOC
    float analyzeVOC(ModeSettings& settings) {
        if (!data.voc_valid) return 0.0f;
        
        // VOC индекс обычно 0-500
        if (data.voc_index > 200.0f) {
            float score = constrain((data.voc_index - 200.0f) / 300.0f, 0.0f, 1.0f);
            
            // Высокий VOC - нужна вентиляция
            int increase = map(data.voc_index, 200, 500, 10, 30);
            decision.target_airflow_percent = constrain(
                decision.target_airflow_percent + increase,
                settings.airflow_min,
                settings.airflow_max
            );
            
            return score;
        }
        
        return 0.0f;
    }
    
    // Принятие решений по действиям
    void decideActions(ModeSettings& settings) {
        // Если нет приоритетного действия - устанавливаем базовый воздухообмен
        if (decision.primary_action.length() == 0) {
            decision.target_airflow_percent = settings.airflow_min;
            decision.primary_action = "maintain";
            decision.reason = "Поддержание комфорта";
        }
        
        // Если не установлены обороты компрессора - выключаем
        if (decision.target_compressor_hz == 0) {
            decision.target_compressor_hz = 0;
        }
        
        // Целевая температура подачи
        if (decision.enable_heating) {
            decision.target_supply_temp = data.temp_target + 10.0f; // +10°C к целевой
        } else if (decision.enable_cooling) {
            decision.target_supply_temp = data.temp_target - 5.0f;  // -5°C к целевой
        } else {
            decision.target_supply_temp = data.temp_target;
        }
    }
    
    // Применение ограничений режима
    void applyModeLimits(ModeSettings& settings) {
        // Ограничиваем воздухообмен
        decision.target_airflow_percent = constrain(
            decision.target_airflow_percent,
            settings.airflow_min,
            settings.airflow_max
        );
        
        // В режиме SLEEP - ограничиваем по шуму
        if (current_mode == CLIMATE_SLEEP) {
            if (decision.target_airflow_percent > settings.noise_limit) {
                decision.target_airflow_percent = settings.noise_limit;
                decision.reason += " (ограничено шумом)";
            }
        }
        
        // В режиме ECO - ограничиваем компрессор
        if (current_mode == CLIMATE_ECO) {
            if (decision.target_compressor_hz > 60) {
                decision.target_compressor_hz = 60;
                decision.reason += " (ECO лимит)";
            }
        }
        
        // При оттайке - минимальная вентиляция
        if (data.defrost_active) {
            decision.target_airflow_percent = settings.airflow_min;
            decision.target_compressor_hz = 0;
            decision.reason = "Режим оттайки";
        }
    }
    
    // Получение текущего решения
    ClimateDecision getCurrentDecision() const {
        return decision;
    }
    
    // Получение текущих данных
    ClimateData getCurrentData() const {
        return data;
    }
    
    // Геттеры
    ClimateMode getMode() const { return current_mode; }
    ControlPriority getPriority() const { return priority; }
    
    String getModeName() const {
        switch(current_mode) {
            case CLIMATE_OFF: return "off";
            case CLIMATE_COMFORT: return "comfort";
            case CLIMATE_ECO: return "eco";
            case CLIMATE_SLEEP: return "sleep";
            case CLIMATE_BOOST: return "boost";
            case CLIMATE_CUSTOM: return "custom";
            default: return "unknown";
        }
    }
    
    String getModeNameRu() const {
        switch(current_mode) {
            case CLIMATE_OFF: return "Выключен";
            case CLIMATE_COMFORT: return "Комфорт";
            case CLIMATE_ECO: return "Эко";
            case CLIMATE_SLEEP: return "Сон";
            case CLIMATE_BOOST: return "Буст";
            case CLIMATE_CUSTOM: return "Пользовательский";
            default: return "Неизвестно";
        }
    }
    
    // Статистика
    void printStatistics() {
        Serial.println("╔══════════════════════════════════════════╗");
        Serial.println("║    СТАТИСТИКА КЛИМАТ-КОНТРОЛЛЕРА         ║");
        Serial.println("╠══════════════════════════════════════════╣");
        Serial.println("  Текущий режим: " + getModeNameRu());
        Serial.println("  Смен режима: " + String(mode_changes_count));
        Serial.println("  Приоритет: " + getPriorityName());
        Serial.println("  Срочность: " + String(decision.urgency * 100, 0) + "%");
        Serial.println("  Действие: " + decision.primary_action);
        Serial.println("  Причина: " + decision.reason);
        Serial.println("╠══════════════════════════════════════════╣");
        Serial.println("  Температура: " + String(data.temp_inside, 1) + "°C " +
                      "(цель " + String(data.temp_target, 1) + "°C)");
        Serial.println("  Влажность: " + String(data.humidity_inside, 0) + "% " +
                      "(цель " + String(data.humidity_target_min, 0) + "-" +
                      String(data.humidity_target_max, 0) + "%)");
        if (data.co2_valid) {
            Serial.println("  CO2: " + String(data.co2_ppm, 0) + " ppm " +
                          "(макс " + String(data.co2_target_max, 0) + " ppm)");
        }
        Serial.println("╠══════════════════════════════════════════╣");
        Serial.println("  Целевой воздухообмен: " + String(decision.target_airflow_percent) + "%");
        Serial.println("  Компрессор: " + String(decision.target_compressor_hz) + " Гц");
        Serial.println("╚══════════════════════════════════════════╝");
    }
    
    String getPriorityName() const {
        switch(priority) {
            case PRIORITY_TEMPERATURE: return "Температура";
            case PRIORITY_HUMIDITY: return "Влажность";
            case PRIORITY_CO2: return "CO2";
            case PRIORITY_BALANCED: return "Сбалансированный";
            default: return "Неизвестно";
        }
    }
    
    // MQTT публикация
    void publishToMQTT(const char* base_topic, 
                       std::function<void(const char*, const char*)> publish_func) {
        String base = String(base_topic) + "climate/";
        
        publish_func((base + "mode").c_str(), getModeName().c_str());
        publish_func((base + "urgency").c_str(), String(decision.urgency * 100, 0).c_str());
        publish_func((base + "action").c_str(), decision.primary_action.c_str());
        publish_func((base + "reason").c_str(), decision.reason.c_str());
        publish_func((base + "target_airflow").c_str(), 
                    String(decision.target_airflow_percent).c_str());
        publish_func((base + "target_compressor").c_str(), 
                    String(decision.target_compressor_hz).c_str());
    }
};

#endif // CLIMATE_CONTROLLER_H
