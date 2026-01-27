// eev_controller.h - Инкапсулированный контроллер EEV
#ifndef EEV_CONTROLLER_H
#define EEV_CONTROLLER_H

#include <Arduino.h>

#include "GyverPID.h"


// Перечисление состояний системы
enum class SystemState {
    IDLE,           // Ожидание (компрессор выключен)
    STARTUP,        // Запуск системы
    STABILIZING,    // Стабилизация после запуска
    RUNNING,        // Рабочий режим с PID
    FAULT,          // Аварийный режим
    SAFETY_HOLD,    // Ожидание после срабатывания защиты
    ADAPTING        // Режим адаптации уставки после аварии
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
    float target_temp;      // Целевая температура
    float outdoor_temp;     // Наружная температура (T0)
};

// Структура для управления (выходные данные)
struct ControlOutput {
    int eev_position;       // Позиция EEV (0-400)
    int eev_correction;     // Коррекция для EEV
    int compressor_speed;   // Рекомендуемые обороты
    float target_sh;        // Целевой суперперегрев
    SystemState state;      // Текущее состояние
    String status_message;  // Статусное сообщение
    bool safety_triggered;  // Флаг срабатывания защиты
    float adaptive_target_sh; // Адаптивная уставка SH
};

// Основной класс контроллера
class EEVController {
private:
    // Внутреннее состояние
    SystemState current_state;
    unsigned long state_start_time;
    unsigned long system_start_time;
    unsigned long last_correction_time;
    
    // Текущая позиция EEV
    int current_eev_position;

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

    GyverPID pid_superheat; // , pid_condenser;
    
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
        int adaptation_time_ms; // Время адаптации после аварии (мс)
        int load_change_threshold; // Порог изменения нагрузки для сброса (%)
    } config;
    
    // Адаптивная уставка
    struct AdaptiveSettings {
        float SH_opt;           // Текущая оптимальная уставка
        unsigned long last_load_change; // Время последнего изменения нагрузки
        float previous_load;    // Предыдущее значение нагрузки
    } adaptive;
    
    // Приватные методы
    void handleIdle(const SensorData& sensors, ControlOutput& output);
    void handleStartup(const SensorData& sensors, ControlOutput& output);
    void handleStabilizing(const SensorData& sensors, ControlOutput& output);
    void handleRunning(const SensorData& sensors, ControlOutput& output);
    void handleSafety(const SensorData& sensors, ControlOutput& output);
    void handleAdaptation(const SensorData& sensors, ControlOutput& output);
    void handleSafetyHold(const SensorData& sensors, ControlOutput& output);

    bool checkSafety(const SensorData& sensors, ControlOutput& output);
    void checkLoadChange(const SensorData& sensors);
    float calculateWeatherFactor(float outdoor_temp) const;
    float mapFloat(float x, float in_min, float in_max, float out_min, float out_max) const;
    bool shouldTransitionToIdle(const SensorData& sensors);
    void applyPID(const SensorData& sensors, ControlOutput& output);
    void calculateSuperheat(const SensorData& sensors, float& sh) const;
    void moveToIdlePosition(ControlOutput& output);
    float calculateRPMFactor(float compressor_rpm);
    float getCurrentTargetSH(float base_sh, float compressor_rpm);
    float calculateBaseTargetSH(float max_sh, float current_rpm);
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
    SystemState getState() const;
    void resetToIdle();
    void forceState(SystemState new_state);
    
    // Геттеры
    int getCurrentEEVPosition() const;
    float getCurrentSuperheat(const SensorData& sensors) const;
    float getAdaptiveTargetSH() const;
    bool isCompressorAllowedToChange(const SensorData& sensors) const;
};
#endif