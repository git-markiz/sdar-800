// humidity_control.ino
#include "ha_config.h"

// Определения переменных (extern объявлены в ha_config.h)
float humidity_inside = 50.0;
float temperature_inside = 22.0;
float humidity_outside = 70.0;
float temperature_outside = -5.0;

float humidity_target_min = 40.0;
float humidity_target_max = 60.0;
float humidity_hysteresis = 2.0;
int airflow_min_health = 30;
int airflow_max_limit = 80;

float abs_humidity_inside = 0.0;
float abs_humidity_outside = 0.0;

HumidityMode humidity_mode = HUMIDITY_AUTO;
bool humidity_data_valid = false;
String humidity_status = "Waiting for data...";

// Расчет абсолютной влажности
float calculateAbsoluteHumidity(float temperature, float relative_humidity) {
    if (temperature < -50 || temperature > 50) return 0.0;
    if (relative_humidity < 0 || relative_humidity > 100) return 0.0;
    
    float t = temperature;
    float rh = relative_humidity;
    
    float es = 6.112 * exp((17.67 * t) / (t + 243.5));
    float e = es * rh / 100.0;
    float a = (e * 100.0) / (461.5 * (t + 273.15));
    
    return a * 1000.0;
}

// Обновление расчетов
void updateHumidityCalculations() {
    abs_humidity_inside = calculateAbsoluteHumidity(temperature_inside, humidity_inside);
    abs_humidity_outside = calculateAbsoluteHumidity(temperature_outside, humidity_outside);
    
    humidity_data_valid = (humidity_inside > 0 && humidity_inside <= 100 && 
                          humidity_outside > 0 && humidity_outside <= 100 &&
                          temperature_inside > -50 && temperature_inside < 50 &&
                          temperature_outside > -50 && temperature_outside < 50);
    
    humidity_status = humidity_data_valid ? "Active" : "Invalid data";
}

// Расчет воздухообмена для влажности
int calculateAirflowForHumidity() {
    if (humidity_mode != HUMIDITY_AUTO) return airflow_target_percent;
    if (!humidity_data_valid) return airflow_target_percent;
    
    float abs_diff = abs_humidity_outside - abs_humidity_inside;
    
    if (humidity_inside < (humidity_target_min - humidity_hysteresis)) {
        return (abs_diff < 0) ? 
               max(airflow_min_health, airflow_target_percent - 30) :
               min(airflow_max_limit, airflow_target_percent + 20);
    }
    
    if (humidity_inside > (humidity_target_max + humidity_hysteresis)) {
        return (abs_diff < 0) ?
               min(airflow_max_limit, airflow_target_percent + 40) :
               max(airflow_min_health, airflow_target_percent - 20);
    }
    
    if (abs_diff < -1.0) {
        int reduction = constrain(abs(abs_diff) * 5, 0, 30);
        return max(airflow_min_health, airflow_target_percent - reduction);
    }
    
    if (abs_diff > 1.0) {
        int increase = constrain(abs_diff * 3, 0, 20);
        return min(airflow_max_limit, airflow_target_percent + increase);
    }
    
    return airflow_target_percent;
}

// Обработка данных с датчиков
void processHumidityData(String sensor_name, float value) {
    if (sensor_name == "humidity_inside") humidity_inside = value;
    else if (sensor_name == "temperature_inside") temperature_inside = value;
    else if (sensor_name == "humidity_outside") humidity_outside = value;
    else if (sensor_name == "temperature_outside") temperature_outside = value;
    
    updateHumidityCalculations();
}

// Отправка данных в MQTT
void sendHumidityData() {
    if (!mqttClient.connected()) return;
    
    String base = String(mqttConfig.base_topic);
    
    mqttClient.publish((base + "humidity/inside").c_str(), String(humidity_inside, 1).c_str());
    mqttClient.publish((base + "humidity/outside").c_str(), String(humidity_outside, 1).c_str());
    mqttClient.publish((base + "humidity/abs_inside").c_str(), String(abs_humidity_inside, 1).c_str());
    mqttClient.publish((base + "humidity/abs_outside").c_str(), String(abs_humidity_outside, 1).c_str());
    mqttClient.publish((base + "humidity/status").c_str(), humidity_status.c_str());
    mqttClient.publish((base + "humidity/mode").c_str(),  String(humidity_mode == HUMIDITY_AUTO ? "auto" : "manual").c_str());
}

// Обработка команд
void handleHumidityCommands(String topicStr, String message) {
    if (topicStr.endsWith("set/humidity_target_min")) {
        humidity_target_min = constrain(message.toFloat(), 20.0, 50.0);
    } else if (topicStr.endsWith("set/humidity_target_max")) {
        humidity_target_max = constrain(message.toFloat(), 40.0, 70.0);
    } else if (topicStr.endsWith("set/humidity_mode")) {
        humidity_mode = (message == "auto") ? HUMIDITY_AUTO : HUMIDITY_MANUAL;
    } else if (topicStr.endsWith("set/humidity_hysteresis")) {
        humidity_hysteresis = constrain(message.toFloat(), 1.0, 5.0);
    } else if (topicStr.endsWith("set/airflow_min_health")) {
        airflow_min_health = constrain(message.toInt(), 20, 50);
    } else if (topicStr.endsWith("set/airflow_max_limit")) {
        airflow_max_limit = constrain(message.toInt(), 60, 100);
    }
}