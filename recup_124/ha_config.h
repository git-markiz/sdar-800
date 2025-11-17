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
void updateDampersControl();
int getSafeFanSpeed(int desired_speed, bool is_eco_mode = false);
void updateFanSpeeds();
float calculateRequiredAirExchange();

#endif