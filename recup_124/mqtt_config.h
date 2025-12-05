#ifndef MQTT_CONFIG_H
#define MQTT_CONFIG_H

#include <FS.h>
#include <SD.h>

struct MQTTConfig {
    char server[64] = "homeassistant.local";
    int port = 1883;
    char user[32] = "login";
    char password[32] = "pass";
    char base_topic[32] = "sundue/sdar-800/";
    bool enabled = true;
    
    // Новые параметры для управления воздухообменом
    struct {
        int eco_flow = 20;      // 20% - эко режим
        int normal_flow = 45;   // 45% - нормальный
        int high_flow = 70;     // 70% - интенсивный
        int turbo_flow = 90;    // 90% - турбо
        int supply_exhaust_diff = 0;  // разница между притоком и вытяжкой (-100..+100)
    } airflow;
};

extern MQTTConfig mqttConfig;
bool loadMQTTConfig();

#endif