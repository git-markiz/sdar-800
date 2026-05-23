#ifndef MQTT_CONFIG_H
#define MQTT_CONFIG_H

#include <FS.h>
#include <SD.h>

struct MQTTConfig {
    // char server[64] = "homeassistant.local";
    char server[64] = "192.168.1.65";
    int port = 1883;
    char user[32] = "mqtt_sdar-800";
    char password[32] = "gz9-fYT";
    char base_topic[32] = "sundue/sdar-800/";
    bool enabled = true;
    char ota_url[128] = "";
    bool ota_enabled = false;
};

// mqtt_server=homeassistant.local
// mqtt_port=1883
// mqtt_user=mqtt_sdar-800
// mqtt_password=gz9-fYT
// base_topic=sundue/sdar-800/
// mqtt_enabled=1
// ota_url=http://192.168.1.65:8123/local/recup_124.ino.bin
// ota_enabled=1

extern MQTTConfig mqttConfig;
bool loadMQTTConfig();

#endif