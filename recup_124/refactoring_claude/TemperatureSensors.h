// TemperatureSensors.h
// Класс для управления всеми датчиками температуры
#ifndef TEMPERATURE_SENSORS_H
#define TEMPERATURE_SENSORS_H

#include <Arduino.h>

class TemperatureSensors {
private:
    static const int SENSOR_COUNT = 12;
    static const unsigned long VALIDITY_TIMEOUT_MS = 5000; // 5 секунд
    
    struct Sensor {
        float temperature;
        bool enabled;
        bool valid;
        unsigned long last_update;
        float min_value;
        float max_value;
        String name;
    };
    
    Sensor sensors[SENSOR_COUNT];
    String error_message;
    
public:
    // Конструктор
    TemperatureSensors() {
        // Инициализация всех датчиков с дефолтными именами и диапазонами
        const char* names[SENSOR_COUNT] = {
            "T0_Outdoor",      // Наружная температура
            "T1_Reserved",     // Резерв
            "T2_Evap_Out",     // После испарителя
            "T3_Evap_In",      // До испарителя
            "T4_Freon_Low",    // Фреон низкого давления
            "T5_After_Recovery", // После рекуператора
            "T6_Supply",       // Приточный воздух
            "T7_Exhaust",      // Вытяжной воздух
            "T8_Condenser",    // Конденсатор
            "T9_Reserved",     // Резерв
            "T10_Reserved",    // Резерв
            "T11_Reserved"     // Резерв
        };
        
        for (int i = 0; i < SENSOR_COUNT; i++) {
            sensors[i].temperature = 0;
            sensors[i].enabled = false;
            sensors[i].valid = false;
            sensors[i].last_update = 0;
            sensors[i].min_value = -50.0f;  // Минимально допустимая температура
            sensors[i].max_value = 100.0f;  // Максимально допустимая температура
            sensors[i].name = names[i];
        }
        
        error_message = "";
    }
    
    // Включение/выключение датчика
    void enableSensor(int num, bool enabled) {
        if (num >= 0 && num < SENSOR_COUNT) {
            sensors[num].enabled = enabled;
            Serial.println((enabled ? "✅ Включен: " : "❌ Отключен: ") + sensors[num].name);
        }
    }
    
    // Установка допустимого диапазона для датчика
    void setRange(int num, float min_val, float max_val) {
        if (num >= 0 && num < SENSOR_COUNT) {
            sensors[num].min_value = min_val;
            sensors[num].max_value = max_val;
        }
    }
    
    // Обновление температуры с проверками
    bool updateTemperature(int num, float value) {
        if (num < 0 || num >= SENSOR_COUNT) {
            return false;
        }
        
        if (!sensors[num].enabled) {
            return false; // Датчик отключен
        }
        
        // Проверка на обрыв (Arduino возвращает 202)
        if (value == 202.0f) {
            sensors[num].valid = false;
            return false;
        }
        
        // Проверка диапазона
        if (value < sensors[num].min_value || value > sensors[num].max_value) {
            sensors[num].valid = false;
            Serial.println("⚠️ " + sensors[num].name + " вне диапазона: " + 
                          String(value, 1) + "°C");
            return false;
        }
        
        // Проверка на резкое изменение (более 10°C за секунду - подозрительно)
        if (sensors[num].valid) {
            unsigned long time_diff = millis() - sensors[num].last_update;
            if (time_diff > 0 && time_diff < 10000) { // В пределах 10 секунд
                float temp_diff = abs(value - sensors[num].temperature);
                float rate = temp_diff / (time_diff / 1000.0f);
                
                if (rate > 10.0f) { // Больше 10°C/сек
                    Serial.println("⚠️ " + sensors[num].name + " подозрительно быстрое изменение: " + 
                                  String(rate, 1) + "°C/s");
                    // Не отклоняем, но логируем
                }
            }
        }
        
        // Обновляем значение
        sensors[num].temperature = value;
        sensors[num].valid = true;
        sensors[num].last_update = millis();
        
        return true;
    }
    
    // Получение температуры
    float getTemperature(int num) {
        if (num >= 0 && num < SENSOR_COUNT && sensors[num].valid) {
            // Проверка актуальности
            if ((millis() - sensors[num].last_update) > VALIDITY_TIMEOUT_MS) {
                sensors[num].valid = false;
                return -999.0f; // Устаревшие данные
            }
            return sensors[num].temperature;
        }
        return -999.0f; // Ошибка
    }
    
    // Проверка валидности датчика
    bool isValid(int num) {
        if (num < 0 || num >= SENSOR_COUNT) {
            return false;
        }
        
        if (!sensors[num].enabled) {
            return false;
        }
        
        // Проверка актуальности данных
        if ((millis() - sensors[num].last_update) > VALIDITY_TIMEOUT_MS) {
            sensors[num].valid = false;
            return false;
        }
        
        return sensors[num].valid;
    }
    
    // Проверка, включен ли датчик
    bool isEnabled(int num) {
        if (num >= 0 && num < SENSOR_COUNT) {
            return sensors[num].enabled;
        }
        return false;
    }
    
    // Получение имени датчика
    String getName(int num) {
        if (num >= 0 && num < SENSOR_COUNT) {
            return sensors[num].name;
        }
        return "Unknown";
    }
    
    // Проверка всех датчиков и формирование отчета об ошибках
    String getErrorReport() {
        error_message = "";
        bool has_errors = false;
        
        for (int i = 0; i < SENSOR_COUNT; i++) {
            if (sensors[i].enabled && !sensors[i].valid) {
                if (!has_errors) {
                    error_message = "Обрыв датчиков: ";
                    has_errors = true;
                } else {
                    error_message += ", ";
                }
                error_message += "T" + String(i);
            }
        }
        
        return error_message;
    }
    
    // Проверка наличия ошибок
    bool hasErrors() {
        for (int i = 0; i < SENSOR_COUNT; i++) {
            if (sensors[i].enabled && !sensors[i].valid) {
                return true;
            }
        }
        return false;
    }
    
    // Получение статистики по датчику
    void printSensorInfo(int num) {
        if (num < 0 || num >= SENSOR_COUNT) return;
        
        Serial.println("=== " + sensors[num].name + " ===");
        Serial.println("  Включен: " + String(sensors[num].enabled ? "Да" : "Нет"));
        Serial.println("  Валиден: " + String(sensors[num].valid ? "Да" : "Нет"));
        Serial.println("  Температура: " + String(sensors[num].temperature, 2) + "°C");
        Serial.println("  Диапазон: " + String(sensors[num].min_value, 1) + "..." + 
                      String(sensors[num].max_value, 1) + "°C");
        Serial.println("  Обновлен: " + String((millis() - sensors[num].last_update) / 1000.0f, 1) + "с назад");
    }
    
    // Печать состояния всех датчиков
    void printAllSensors() {
        Serial.println("=== Состояние всех датчиков ===");
        for (int i = 0; i < SENSOR_COUNT; i++) {
            if (sensors[i].enabled) {
                Serial.print("T" + String(i) + " (" + sensors[i].name + "): ");
                if (sensors[i].valid) {
                    Serial.println(String(sensors[i].temperature, 1) + "°C");
                } else {
                    Serial.println("ОШИБКА");
                }
            }
        }
    }
    
    // Сброс всех датчиков
    void reset() {
        for (int i = 0; i < SENSOR_COUNT; i++) {
            sensors[i].valid = false;
            sensors[i].last_update = 0;
        }
    }
    
    // Индексы датчиков (для удобства)
    enum SensorIndex {
        T0_OUTDOOR = 0,
        T1_RESERVED = 1,
        T2_EVAP_OUT = 2,
        T3_EVAP_IN = 3,
        T4_FREON_LOW = 4,
        T5_AFTER_RECOVERY = 5,
        T6_SUPPLY = 6,
        T7_EXHAUST = 7,
        T8_CONDENSER = 8,
        T9_RESERVED = 9,
        T10_RESERVED = 10,
        T11_RESERVED = 11
    };
};

#endif // TEMPERATURE_SENSORS_H
