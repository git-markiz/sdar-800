#include "mqtt_config.h"
#include <GParser.h>

MQTTConfig mqttConfig;

bool loadMQTTConfig() {
    Serial.println("Loading MQTT config from SD...");
    
    if (!SD.exists("/mqtt_config.txt")) {
        Serial.println("MQTT config file not found, using defaults");
        return false;
    }

    File file = SD.open("/mqtt_config.txt");
    if (!file) {
        Serial.println("Failed to open MQTT config file");
        return false;
    }

    while (file.available()) {
        String line = file.readStringUntil('\n');
        line.trim();
        
        if (line.startsWith("mqtt_server=")) {
            String value = line.substring(12);
            value.toCharArray(mqttConfig.server, sizeof(mqttConfig.server));
        }
        else if (line.startsWith("mqtt_port=")) {
            mqttConfig.port = line.substring(10).toInt();
        }
        else if (line.startsWith("mqtt_user=")) {
            String value = line.substring(10);
            value.toCharArray(mqttConfig.user, sizeof(mqttConfig.user));
        }
        else if (line.startsWith("mqtt_password=")) {
            String value = line.substring(14);
            value.toCharArray(mqttConfig.password, sizeof(mqttConfig.password));
        }
        else if (line.startsWith("base_topic=")) {
            String value = line.substring(11);
            value.toCharArray(mqttConfig.base_topic, sizeof(mqttConfig.base_topic));
        }
        else if (line.startsWith("mqtt_enabled=")) {
            mqttConfig.enabled = (line.substring(13).toInt() == 1);
        }
        else if (line.startsWith("airflow_eco=")) {
            mqttConfig.airflow.eco_flow = line.substring(12).toInt();
        }
        else if (line.startsWith("airflow_normal=")) {
            mqttConfig.airflow.normal_flow = line.substring(15).toInt();
        }
        else if (line.startsWith("airflow_high=")) {
            mqttConfig.airflow.high_flow = line.substring(13).toInt();
        }
        else if (line.startsWith("airflow_turbo=")) {
            mqttConfig.airflow.turbo_flow = line.substring(14).toInt();
        }
        else if (line.startsWith("airflow_diff=")) {
            mqttConfig.airflow.supply_exhaust_diff = line.substring(13).toInt();
        }
    }
    
    file.close();
    Serial.println("MQTT config loaded successfully");
    return true;
}