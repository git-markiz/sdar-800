// humidity_control.ino
#include "ha_config.h"

// Конфигурационные параметры влажности
float humidity_target_min = 40.0;    // Минимальная комфортная влажность (%)
float humidity_target_max = 60.0;    // Максимальная комфортная влажность (%)
float humidity_hysteresis = 2.0;     // Гистерезис (%)

// Расчетные параметры
float abs_humidity_inside = 0.0;     // Абсолютная влажность внутри (г/м³)
float abs_humidity_outside = 0.0;    // Абсолютная влажность снаружи (г/м³)
float humidity_comfort_min = 0.0;    // Абсолютная влажность для комфорта (г/м³)


HumidityMode humidity_mode = HUMIDITY_AUTO;

// Минимальный и максимальный воздухообмен
int airflow_min_health = 30;    // Минимальный санитарный воздухообмен (%)
int airflow_max_limit = 80;     // Максимальный при контроле влажности (%)

// Расчет абсолютной влажности (г/м³)
float calculateAbsoluteHumidity(float temperature, float relative_humidity) {
    if (temperature < -50 || temperature > 50) return 0.0;
    if (relative_humidity < 0 || relative_humidity > 100) return 0.0;
    
    // Формула для абсолютной влажности
    // A ≈ (6.112 * exp((17.67 * T)/(T+243.5)) * RH * 2.1674) / (273.15 + T)
    
    float t = temperature;
    float rh = relative_humidity;
    
    // Давление насыщенного водяного пара (гПа)
    float es = 6.112 * exp((17.67 * t) / (t + 243.5));
    
    // Парциальное давление водяного пара (гПа)
    float e = es * rh / 100.0;
    
    // Абсолютная влажность (г/м³)
    float a = (e * 100.0) / (461.5 * (t + 273.15));
    
    return a * 1000.0;  // Конвертация в г/м³
}

// Обновление расчетных параметров
void updateHumidityCalculations() {
    // Рассчитываем абсолютную влажность
    abs_humidity_inside = calculateAbsoluteHumidity(st6, st7);  // st6 - температура притока, st7 - влажность?
    abs_humidity_outside = calculateAbsoluteHumidity(st0, st1); // st0 - температура уличная, st1 - влажность уличная
    
    // Рассчитываем абсолютную влажность для комфортного минимума
    humidity_comfort_min = calculateAbsoluteHumidity(st6, humidity_target_min);
}

// Основная функция контроля влажности
int calculateAirflowForHumidity() {
    if (humidity_mode != HUMIDITY_AUTO) {
        return airflow_target_percent;  // В ручном режиме не вмешиваемся
    }
    
    // Получаем текущую относительную влажность внутри
    float current_humidity = st7;  // Предполагаем, что st7 - влажность внутри
    
    // Проверяем, есть ли данные
    if (current_humidity < 0 || current_humidity > 100) {
        return airflow_target_percent;  // Нет данных - возвращаем заданное значение
    }
    
    // Рассчитываем разницу абсолютной влажности
    float abs_diff = abs_humidity_outside - abs_humidity_inside;
    
    // Логика управления
    if (current_humidity < (humidity_target_min - humidity_hysteresis)) {
        // Слишком сухо внутри
        if (abs_diff < 0) {
            // На улице суше чем внутри - УМЕНЬШАЕМ воздухообмен
            Serial.println("🟡 ВЛАЖНОСТЬ: Слишком сухо, на улице суше - уменьшаем воздухообмен");
            return max(airflow_min_health, airflow_target_percent - 30);
        } else {
            // На улице влажнее чем внутри - УВЕЛИЧИВАЕМ воздухообмен
            Serial.println("🟡 ВЛАЖНОСТЬ: Слишком сухо, на улице влажнее - увеличиваем воздухообмен");
            return min(airflow_max_limit, airflow_target_percent + 20);
        }
        
    } else if (current_humidity > (humidity_target_max + humidity_hysteresis)) {
        // Слишком влажно внутри
        if (abs_diff < 0) {
            // На улице суше чем внутри - УВЕЛИЧИВАЕМ воздухообмен для осушения
            Serial.println("🟡 ВЛАЖНОСТЬ: Слишком влажно, на улице суше - увеличиваем воздухообмен");
            return min(airflow_max_limit, airflow_target_percent + 40);
        } else {
            // На улице влажнее чем внутри - УМЕНЬШАЕМ воздухообмен
            Serial.println("🟡 ВЛАЖНОСТЬ: Слишком влажно, на улице влажнее - уменьшаем воздухообмен");
            return max(airflow_min_health, airflow_target_percent - 20);
        }
        
    } else {
        // Влажность в норме
        if (abs_diff < -1.0) {
            // На улице значительно суше - уменьшаем воздухообмен для сохранения влаги
            int reduction = constrain(abs(abs_diff) * 5, 0, 30);
            return max(airflow_min_health, airflow_target_percent - reduction);
        } else if (abs_diff > 1.0) {
            // На улице влажнее - можно увеличить воздухообмен
            int increase = constrain(abs_diff * 3, 0, 20);
            return min(airflow_max_limit, airflow_target_percent + increase);
        } else {
            // Баланс - используем заданное значение
            return airflow_target_percent;
        }
    }
}

// Отправка данных о влажности в MQTT
void sendHumidityData() {
    if (!mqttClient.connected()) return;
    
    String base = String(mqttConfig.base_topic);
    
    mqttClient.publish((base + "humidity/inside").c_str(), String(st7, 1).c_str());
    mqttClient.publish((base + "humidity/outside").c_str(), String(st1, 1).c_str());
    mqttClient.publish((base + "humidity/abs_inside").c_str(), String(abs_humidity_inside, 1).c_str());
    mqttClient.publish((base + "humidity/abs_outside").c_str(), String(abs_humidity_outside, 1).c_str());
    mqttClient.publish((base + "humidity/target_min").c_str(), String(humidity_target_min, 1).c_str());
    mqttClient.publish((base + "humidity/target_max").c_str(), String(humidity_target_max, 1).c_str());
    mqttClient.publish((base + "humidity/mode").c_str(), String(humidity_mode == HUMIDITY_AUTO ? "auto" : "manual").c_str());
}

// Обработка MQTT команд для влажности
void handleHumidityCommands(String topicStr, String message) {
    if (topicStr.endsWith("set/humidity_target_min")) {
        float value = message.toFloat();
        humidity_target_min = constrain(value, 20.0, 50.0);
        
    } else if (topicStr.endsWith("set/humidity_target_max")) {
        float value = message.toFloat();
        humidity_target_max = constrain(value, 40.0, 70.0);
        
    } else if (topicStr.endsWith("set/humidity_mode")) {
        if (message == "auto") {
            humidity_mode = HUMIDITY_AUTO;
        } else if (message == "manual") {
            humidity_mode = HUMIDITY_MANUAL;
        }
        
    } else if (topicStr.endsWith("set/humidity_hysteresis")) {
        float value = message.toFloat();
        humidity_hysteresis = constrain(value, 1.0, 5.0);
    }
}