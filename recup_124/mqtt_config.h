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
};

extern MQTTConfig mqttConfig;
bool loadMQTTConfig();

#endif