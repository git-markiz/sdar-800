#ifndef HA_CONFIG_H
#define HA_CONFIG_H

#include <PubSubClient.h>
#include <WiFi.h>
#include "mqtt_config.h"

// Используем настройки из структуры
#define HA_MQTT_ENABLED mqttConfig.enabled

const bool OTA_UPDATES_ENABLED = false; // Отключаем авто-обновления

// Глобальные переменные для HA
extern WiFiClient espClient;
extern PubSubClient mqttClient;
extern bool eco_mode;
extern bool presence_detected;
extern float eco_air_flow;
extern bool manual_damper_control;
extern bool manual_damper_state;

// Прототипы функций
void initMQTT();
void reconnectMQTT();
void sendBasicMQTTData();
void sendTemperatureData();
void sendFanData();
void sendDefrostData();
void sendEEVData();
void sendDamperStatus();
void mqttCallback(char* topic, byte* payload, unsigned int length);
int getSafeFanSpeed(int desired_speed, bool is_eco_mode = false);
void updateFanSpeeds();
float calculateRequiredAirExchange();

// Режим влажности
enum HumidityMode {
    HUMIDITY_AUTO = 0,
    HUMIDITY_MANUAL = 1
};

// Контроль влажности
extern float humidity_target_min;
extern float humidity_target_max;
extern float humidity_hysteresis;
extern float abs_humidity_inside;
extern float abs_humidity_outside;
extern int airflow_min_health;
extern int airflow_max_limit;
extern HumidityMode humidity_mode;

// Прототипы функций
void updateHumidityCalculations();
int calculateAirflowForHumidity();
void sendHumidityData();
void handleHumidityCommands(String topicStr, String message);
float calculateAbsoluteHumidity(float temperature, float relative_humidity);

#endif