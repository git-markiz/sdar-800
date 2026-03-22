#ifndef MQTT_ADAPTER_H
#define MQTT_ADAPTER_H

#include <Arduino.h>
#include <PubSubClient.h>
#include "external_command.h"
#include "io_feature_flags.h"

// MQTT topic types
enum class MqttTopicType {
  SET_POWER,           // set/power
  SET_MODE,            // set/mode
  SET_TEMPERATURE,     // set/temperature
  SET_FAN_SUPPLY,      // set/custom_supply_speed
  SET_FAN_EXHAUST,     // set/custom_exhaust_speed
  SET_DEFROST_CONTROL, // set/defrost_control
  SET_DAMPER_CONTROL,  // set/damper_control
  SET_AIRFLOW_PERCENT, // set/airflow_percent
  SET_AIRFLOW_DIFF,    // set/airflow_diff
  SET_HUMIDITY_TARGET, // set/humidity_target_max/min
  SET_HUMIDITY_MODE,   // set/humidity_mode
  SENSOR_HUMIDITY,     // sensors/humidity/inside/outside
  SENSOR_TEMPERATURE,  // sensors/temperature/inside/outside
  UNKNOWN_TOPIC
};

// MQTT command structure
struct MqttCommand {
  MqttTopicType topic_type;
  String full_topic;
  String message;
  uint32_t timestamp_ms;
  bool valid;
  
  MqttCommand() : topic_type(MqttTopicType::UNKNOWN_TOPIC), 
                 timestamp_ms(0), valid(false) {}
  
  MqttCommand(MqttTopicType type, const String& topic, const String& msg)
    : topic_type(type), full_topic(topic), message(msg), 
      timestamp_ms(millis()), valid(true) {}
};

// MQTT Adapter class
class MqttAdapter {
public:
  MqttAdapter();
  
  // Initialize adapter
  void init();
  
  // Process MQTT callback (called from legacy mqttCallback)
  void processCallback(char* topic, byte* payload, unsigned int length);
  
  // Parse topic to determine type
  MqttTopicType parseTopicType(const String& topic);
  
  // Convert MQTT command to external command
  ExternalCommand convertToExternalCommand(const MqttCommand& mqtt_cmd);
  
  // Send MQTT data (publishing)
  bool publishStatus(const String& status);
  bool publishTemperature(float current_temp, float target_temp);
  bool publishCompressorSpeed(int speed);
  bool publishPowerState(bool power_on);
  bool publishMode(int mode);
  bool publishFanData(int supply_speed, int exhaust_speed, bool supply_on, bool exhaust_on);
  bool publishDefrostData(bool active, const String& state);
  bool publishDamperStatus(bool is_open, bool manual_control);
  
  // Statistics
  uint32_t getCommandsReceived() const { return commands_received_; }
  uint32_t getCommandsProcessed() const { return commands_processed_; }
  uint32_t getPublishCount() const { return publish_count_; }
  uint32_t getParseErrors() const { return parse_errors_; }
  
  // Error handling
  const String& getLastError() const { return last_error_; }

private:
  // Command processing helpers
  bool processSystemCommand(const MqttCommand& cmd, ExternalCommand& ext_cmd);
  bool processThermalCommand(const MqttCommand& cmd, ExternalCommand& ext_cmd);
  bool processAirflowCommand(const MqttCommand& cmd, ExternalCommand& ext_cmd);
  bool processSensorCommand(const MqttCommand& cmd, ExternalCommand& ext_cmd);
  
  // Legacy bridge functions
  void bridgeToLegacyPowerControl(const MqttCommand& cmd);
  void bridgeToLegacyModeControl(const MqttCommand& cmd);
  void bridgeToLegacyTempControl(const MqttCommand& cmd);
  void bridgeToLegacyFanControl(const MqttCommand& cmd);
  void bridgeToLegacyDefrostControl(const MqttCommand& cmd);
  void bridgeToLegacyDamperControl(const MqttCommand& cmd);
  
  // Validation
  bool validateCommand(const MqttCommand& cmd);
  bool validateSystemState(const MqttCommand& cmd);
  
  // Topic parsing helpers
  bool topicEndsWith(const String& topic, const char* suffix);
  String extractBaseTopic(const String& full_topic);
  
  // Publishing helpers
  bool publishToTopic(const String& topic_suffix, const String& value);
  String getBaseTopic();
  
  // Statistics
  uint32_t commands_received_;
  uint32_t commands_processed_;
  uint32_t publish_count_;
  uint32_t parse_errors_;
  
  // Error tracking
  String last_error_;
  
  // MQTT client reference (external)
  PubSubClient* mqtt_client_;
};

// Global adapter instance
extern MqttAdapter g_mqtt_adapter;

#endif // MQTT_ADAPTER_H