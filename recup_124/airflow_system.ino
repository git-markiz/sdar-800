// airflow_system.ino
#include "ha_config.h"



// Глобальные переменные для управления воздухообменом
int airflow_target_percent = 45;  // Целевой процент (0-100%)
int airflow_supply_exhaust_diff = 0;  // Разница между притоком и вытяжкой
bool airflow_auto_balance = false;  // Авто пока заглушка (calculateAutoBalance=0); баланс — set/airflow_diff

// Функция для получения безопасной скорости вентилятора
int getSafeFanSpeed(int desired_speed) {
    int min_speed = 20;  // Минимальная безопасная скорость
    
    // Защита от замерзания испарителя
    if (modeHP == 1 && st2 < 5.0) {
        min_speed = max(min_speed, 40);
    }
    
    // При очень низких температурах
    if (st0 < -10.0) {
        min_speed = max(min_speed, 30);
    }
    
    // При оттайке - минимальные обороты
    if (Flag_OttaikaON) {
        min_speed = max(min_speed, 30);
    }
    
    return constrain(desired_speed, min_speed, 100);
}

// Распределение diff между притоком и вытяжкой: fan_pr - fan_v == diff
static void applyAirflowBalance(int safe_speed, int diff) {
    int supply_add = (diff + 1) / 2;
    int exhaust_sub = diff - supply_add;
    fan_pr = constrain(safe_speed + supply_add, 0, 100);
    fan_v = constrain(safe_speed - exhaust_sub, 0, 100);
}

// Главная функция обновления скоростей вентиляторов
void updateAirflow() {
    int target_airflow = (humidity_mode == HUMIDITY_AUTO && humidity_data_valid) ?
                         calculateAirflowForHumidity() : airflow_target_percent;
    
    int safe_speed = getSafeFanSpeed(target_airflow);
    int diff = airflow_auto_balance ? calculateAutoBalance() : airflow_supply_exhaust_diff;
    applyAirflowBalance(safe_speed, diff);
}

// Автоматическая балансировка на основе разницы давлений
int calculateAutoBalance() {
    // Если есть датчики давления/разницы - используем их
    // Пока возвращаем 0 (сбалансированно)
    return 0;
}

// Расчет реального воздухообмена
float calculateRealAirflow() {
    // Базовая производительность 800 м³/ч при 100%
    float base_capacity = 800.0;
    
    // Средняя скорость
    float avg_speed = (fan_pr + fan_v) / 2.0;
    
    // Реальный расход
    float real_flow = base_capacity * (avg_speed / 100.0);
    
    // Коррекция на перепад давления
    float pressure_factor = 1.0 - (abs(fan_pr - fan_v) / 200.0);
    
    return real_flow * pressure_factor;
}

// Отправка данных о воздухообмене в MQTT
void sendAirflowData(float real_flow) {
    if (!mqttClient.connected()) return;
    
    String base = String(mqttConfig.base_topic);
    mqttClient.publish((base + "airflow/target_percent").c_str(), String(airflow_target_percent).c_str());
    mqttClient.publish((base + "airflow/real_flow").c_str(), String(real_flow, 1).c_str());
    mqttClient.publish((base + "airflow/supply_speed").c_str(), String(fan_pr).c_str());
    mqttClient.publish((base + "airflow/exhaust_speed").c_str(), String(fan_v).c_str());
    mqttClient.publish((base + "airflow/speed_difference").c_str(), String(fan_pr - fan_v).c_str());
    mqttClient.publish((base + "airflow/balance_diff").c_str(), String(airflow_supply_exhaust_diff).c_str());
    mqttClient.publish((base + "airflow/auto_balance").c_str(), airflow_auto_balance ? "ON" : "OFF");
   //  для совместимости                //    
    mqttClient.publish((base + "fans/supply/speed").c_str(), String(fan_pr).c_str());
    mqttClient.publish((base + "fans/exhaust/speed").c_str(), String(fan_v).c_str());
    mqttClient.publish((base + "fans/supply/state").c_str(), sR5 ? "ON" : "OFF");
    mqttClient.publish((base + "fans/exhaust/state").c_str(), sR6 ? "ON" : "OFF");
}

// Обработка MQTT команд для воздухообмена
void handleAirflowCommands(String topicStr, String message) {
    if (topicStr.endsWith("set/airflow_percent")) {
        // Новый слайдер: 0-100%
        int percent = message.toInt();
        percent = constrain(percent, 0, 100);
        airflow_target_percent = percent;

        updateAirflow();
        sendAirflowData(calculateRealAirflow());

    } else if (topicStr.endsWith("set/airflow_diff")) {
        // Баланс = fan_pr - fan_v (%); при diff=10 приток +5, вытяжка -5 от базы
        int diff = message.toInt();
        diff = constrain(diff, -30, 30);
        airflow_supply_exhaust_diff = diff;
        airflow_auto_balance = false;

        updateAirflow();
        sendAirflowData(calculateRealAirflow());

    } else if (topicStr.endsWith("set/airflow_auto_balance")) {
        // Вкл/выкл авто балансировки
        airflow_auto_balance = (message == "ON");
        
        updateAirflow();
    }
}