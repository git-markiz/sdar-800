#ifndef HA_CONFIG_H
#define HA_CONFIG_H

#include <PubSubClient.h>
#include <WiFi.h>
#include "mqtt_config.h"

// Используем настройки из структуры
#define HA_MQTT_ENABLED mqttConfig.enabled

/** Legacy .kz OTA; основной канал — mqttConfig.ota_enabled + HA. */
const bool OTA_LEGACY_KZ_ENABLED = false;

// Глобальные переменные для HA
extern WiFiClient espClient;
extern PubSubClient mqttClient;
extern bool eco_mode;
extern bool presence_detected;
extern float eco_air_flow;
extern bool manual_damper_control;
extern bool manual_damper_state;
/** Ручной EEV из HA: true — цель manual_eev_target, иначе таблица/PID. */
extern bool manual_eev_control;
extern int manual_eev_target;
#define EEV_MANUAL_POS_MIN 0
#define EEV_MANUAL_POS_MAX 250
/** Разрешение компрессора по MQTT (топик set/compressor); не путать с фактическими оборотами. */
extern bool compressorMqttPermit;

// Прототипы функций
void initMQTT();
void reconnectMQTT();
void sendBasicMQTTData();
void sendTemperatureData();
void sendFanData();
void sendDefrostData();
void sendEEVData();
void sendEEVModeTelemetry();
void sendDamperStatus();
void mqttCallback(char* topic, byte* payload, unsigned int length);
void persistCustToSD();

bool canStartOta(String& reason);
void publishOtaState(const char* state);
void publishOtaProgress(int percent);
void publishOtaError(const char* msg);
void publishFirmwareVersion();
bool UpdateSoftFromUrl(const char* url);
void handleFirmwareUpdateCommand(const String& message);
void progressCallBack(size_t currSize, size_t totalSize);

// Глобальные переменные для управления воздухообменом
extern int airflow_target_percent;  // Целевой процент (0-100%)
extern int airflow_supply_exhaust_diff;  // Разница между притоком и вытяжкой
extern bool airflow_auto_balance;  // Автоматическая балансировка

void updateAirflow();
float calculateRealAirflow();
void sendAirflowData(float real_flow);
void handleAirflowCommands(String topicStr, String message);
int getSafeFanSpeed(int desired_speed);

// Режим влажности
enum HumidityMode {
    HUMIDITY_AUTO = 0,
    HUMIDITY_MANUAL = 1
};

// Контроль влажности
// Данные с датчиков влажности
extern float humidity_inside;
extern float temperature_inside;
extern float humidity_outside;
extern float temperature_outside;

extern float humidity_target_min;
extern float humidity_target_max;
extern float humidity_hysteresis;
extern float abs_humidity_inside;
extern float abs_humidity_outside;
extern int airflow_min_health;
extern int airflow_max_limit;
extern HumidityMode humidity_mode;
extern bool humidity_data_valid;
extern String humidity_status;

// Прототипы функций
void updateHumidityCalculations();
int calculateAirflowForHumidity();
void sendHumidityData();
void handleHumidityCommands(String topicStr, String message);
void processHumidityData(String sensor_name, float value);
float calculateAbsoluteHumidity(float temperature, float relative_humidity);

#endif