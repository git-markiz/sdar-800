// eev_controller.h - Инкапсулированный контроллер EEV
#ifndef EEV_CONTROLLER_H
#define EEV_CONTROLLER_H

#include <Arduino.h>

#include "GyverPID.h"

// Класс для анализа тренда суперперегрева
class TrendAnalyzer {
private:
    static const int WINDOW_SIZE = 12; // 60 сек при интервале 5 сек
    struct DataPoint {
        float value;
        unsigned long timestamp;
    };
    
    DataPoint window[WINDOW_SIZE];
    int window_index = 0;
    bool window_full = false;
    
public:
    void addPoint(float value, unsigned long timestamp = 0) {
        if (timestamp == 0) {
            timestamp = millis();
        }
        window[window_index] = {value, timestamp};
        window_index = (window_index + 1) % WINDOW_SIZE;
        if (window_index == 0) window_full = true;
    }
    
    bool calculateTrend(float& slope_deg_per_min, float& intercept, float& predicted_60s) {
        int n = window_full ? WINDOW_SIZE : window_index;
        if (n < 3) return false; // нужно минимум 3 точки
        
        // Преобразуем время в секунды относительно первого значения
        float sum_x = 0, sum_y = 0, sum_xy = 0, sum_xx = 0;
        float first_time = window[0].timestamp / 1000.0f;
        
        for (int i = 0; i < n; i++) {
            float x = (window[i].timestamp / 1000.0f) - first_time;
            float y = window[i].value;
            
            sum_x += x;
            sum_y += y;
            sum_xy += x * y;
            sum_xx += x * x;
        }
        
        // Линейная регрессия: y = slope * x + intercept
        float denominator = (n * sum_xx - sum_x * sum_x);
        if (abs(denominator) < 0.001f) return false;
        
        // slope в °C/сек, потом переводим в °C/мин
        float slope_deg_per_sec = (n * sum_xy - sum_x * sum_y) / denominator;
        slope_deg_per_min = slope_deg_per_sec * 60.0f;
        
        intercept = (sum_y - slope_deg_per_sec * sum_x) / n;
        
        // Предсказание на 60 секунд вперед от последней точки
        float last_time = (window[n-1].timestamp / 1000.0f) - first_time;
        predicted_60s = slope_deg_per_sec * (last_time + 60.0f) + intercept;
        
        return true;
    }
    
    void clear() {
        window_index = 0;
        window_full = false;
    }
    
    bool isWindowFull() const {
        return window_full;
    }
    
    int getWindowSize() const {
        return window_full ? WINDOW_SIZE : window_index;
    }
};


// Перечисление состояний EEV (EevState — отдельно от app::SystemState struct)
enum class EevState {
    IDLE,           // Ожидание (компрессор выключен)
    STARTUP,        // Запуск системы
    STABILIZING,    // Стабилизация после запуска
    RUNNING,        // Рабочий режим с PID
    FAULT,          // Аварийный режим
    SAFETY_HOLD,    // Ожидание после срабатывания защиты
    ADAPTING,       // Режим адаптации уставки после аварии
    DEFROST         // Режим оттайки (фиксированная позиция EEV)
};

// Структура для датчиков (входные данные)
struct SensorData {
    float evaporator_out;   // T2 - температура после испарителя
    float refrigerant_out;  // T4 - температура фреона на выходе испарителя
    float condenser_temp;   // T8 - температура конденсатора
    float supply_air;       // T6 - температура приточного воздуха
    int compressor_rpm;     // Обороты компрессора
    bool compressor_running;
    bool system_enabled;
    int mode;               // 1=нагрев, 2=охлаждение
    bool defrost_mode;
    float target_temp;      // Целевая температура
    float outdoor_temp;     // Наружная температура (T0)
    float ventilation_percent; // % скорости вентилятора
};

// Структура для управления (выходные данные)
struct ControlOutput {
    int eev_position;       // Позиция EEV (0-400)
    int eev_correction;     // Коррекция для EEV
    int compressor_speed;   // Рекомендуемые обороты
    float target_sh;        // Целевой суперперегрев
    EevState state;        // Текущее состояние
    String status_message;  // Статусное сообщение
    bool safety_triggered;  // Флаг срабатывания защиты
    float adaptive_target_sh; // Адаптивная уставка SH
};

// Основной класс контроллера
class EEVController {
private:
    // Внутреннее состояние
    EevState current_state;
    unsigned long state_start_time;
    unsigned long system_start_time;
    unsigned long last_correction_time;
    
    // Текущая позиция EEV
    int current_eev_position;

    // Целевая позиция EEV в режиме оттайки (от DefrostController)
    int defrost_target_position_;

    // Для отслеживания максимального SH перед падением
    float max_sh_before_drop;
    bool tracking_max_sh;
    
    // Таблица запуска
    struct StartupPoint {
        int time_sec;
        float target_sh;
        int eev_position;
    };
    
    static const StartupPoint startup_table[6];

    GyverPID pid_temperature; // Внешний контур для температуры
    GyverPID pid_superheat; // контур для суперперегрева
    
    // Конфигурация
    struct Config {
        float target_superheat;
        float min_superheat;
        float max_superheat;
        float condenser_limit;
        float freeze_protection;
        int eev_min, eev_max;
        int eev_max_step;
        int compressor_delay;
        int idle_eev_position;  // Позиция EEV в режиме ожидания
        int defrost_eev_position; // Позиция EEV в режиме оттайки
        int adaptation_time_ms; // Время адаптации после аварии (мс)
        int load_change_threshold; // Порог изменения нагрузки для сброса (%)
    } config;
    
    // Адаптивная уставка
    struct AdaptiveSettings {
        float SH_opt;           // Текущая оптимальная уставка
        unsigned long last_load_change; // Время последнего изменения нагрузки
        float previous_load;    // Предыдущее значение нагрузки
    } adaptive;
    
    // Анализатор тренда SH
    TrendAnalyzer trend_analyzer;
    float last_trend_slope = 0;
    float last_prediction = 0;
    unsigned long last_trend_update = 0;
    static const int TREND_UPDATE_INTERVAL_MS = 1000; // 5 секунд

    // Приватные методы
    void handleIdle(const SensorData& sensors, ControlOutput& output);
    void handleStartup(const SensorData& sensors, ControlOutput& output);
    void handleStabilizing(const SensorData& sensors, ControlOutput& output);
    void handleRunning(const SensorData& sensors, ControlOutput& output);
    void handleSafety(const SensorData& sensors, ControlOutput& output);
    void handleAdaptation(const SensorData& sensors, ControlOutput& output);
    void handleSafetyHold(const SensorData& sensors, ControlOutput& output);
    void handleDefrost(const SensorData& sensors, ControlOutput& output);

    bool checkSafety(const SensorData& sensors, ControlOutput& output);
    void checkLoadChange(const SensorData& sensors);
    float calculateWeatherFactor(float outdoor_temp) const;
    float mapFloat(float x, float in_min, float in_max, float out_min, float out_max) const;
    bool shouldTransitionToIdle(const SensorData& sensors);
    void applyPID(const SensorData& sensors, ControlOutput& output);
    void calculateSuperheat(const SensorData& sensors, float& sh) const;
    float calculateTemperatureCorrection(const SensorData& sensors);
    void moveToIdlePosition(ControlOutput& output);
    float calculateRPMFactor(float compressor_rpm);
    float getCurrentTargetSH(const SensorData& sensors);
    float calculateBaseTargetSH(float max_sh, const SensorData& sensors);
    float calculateSHFromVentilation(float ventilation_percent);
    float monitorSHRate(float current_sh, float* sh_rate_out = nullptr, float* predicted_sh_out = nullptr);
    
public:
    // Конструктор
    EEVController();
    
    // Публичные методы
    void initialize();
    void update(const SensorData& sensors, ControlOutput& output);
    
    // Адаптивные методы
    void resetAdaptiveSettings(float outdoor_temp);
    void setLoadValues(float airflow_percent, int compressor_rpm, float delta_T);
    
    // Конфигурация
    void setTargetSuperheat(float sh);
    void setLimits(int min_pos, int max_pos, int max_step);
    void setIdlePosition(int position);
    void setPIDParams(float kp, float ki, float kd);
    
    // Состояние системы
    EevState getState() const;
    void resetToIdle();
    void forceState(EevState new_state);
    
    /** Целевая позиция EEV в режиме оттайки (задаётся из DefrostController). */
    void setDefrostTargetPosition(int position);

    // Геттеры
    int getCurrentEEVPosition() const;
    int getDefrostTargetPosition() const;
    float getCurrentSuperheat(const SensorData& sensors) const;
    float getAdaptiveTargetSH() const;
    bool isCompressorAllowedToChange(const SensorData& sensors) const;

    // Методы для анализа тренда
    float getCurrentTrendSlope() const { return last_trend_slope; }
    float getPredictedSH() const { return last_prediction; }
    int getTrendWindowSize() const { return trend_analyzer.getWindowSize(); }
    bool isTrendWindowFull() const { return trend_analyzer.isWindowFull(); }
    void resetTrendAnalyzer();
};
#endif