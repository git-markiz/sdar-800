#include "mqtt_adapter.h"
#include "command_dispatcher.h"
#include "command_trace.h"

// External references to legacy variables and functions
extern bool SET_ON;
extern int T_goal, modeHP;
extern int fan_pr, fan_v;
extern bool manual_damper_control, manual_damper_state;
extern PubSubClient mqttClient;

// External MQTT config structure
struct MqttConfig {
  char base_topic[64];
  char server[64];
  int port;
  char user[32];
  char password[32];
};
extern MqttConfig mqttConfig;

// Legacy functions
extern void Ottaika_START();
extern void Ottaika_STOP();
extern void sendDamperStatus();

// Global adapter instance
MqttAdapter g_mqtt_adapter;

MqttAdapter::MqttAdapter() 
  : commands_received_(0), commands_processed_(0), publish_count_(0), 
    parse_errors_(0), mqtt_client_(&mqttClient) {
}

void MqttAdapter::init() {
  commands_received_ = 0;
  commands_processed_ = 0;
  publish_count_ = 0;
  parse_errors_ = 0;
  last_error_ = "";
  
  Serial.println("MqttAdapter initialized");
}

void MqttAdapter::processCallback(char* topic, byte* payload, unsigned int length) {
  commands_received_++;
  
  // Convert payload to string
  String message;
  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }
  
  String topicStr = String(topic);
  
  #if FF_S2_TRACE_COMPARE
  Serial.println("MQTT Received: " + topicStr + " = " + message);
  #endif
  
  // Parse topic type
  MqttTopicType topic_type = parseTopicType(topicStr);
  
  if (topic_type == MqttTopicType::UNKNOWN_TOPIC) {
    parse_errors_++;
    last_error_ = "Unknown MQTT topic: " + topicStr;
    return;
  }
  
  // Create MQTT command
  MqttCommand mqtt_cmd(topic_type, topicStr, message);
  
  // Validate command
  if (!validateCommand(mqtt_cmd)) {
    parse_errors_++;
    return;
  }
  
  #if FF_S2_MQTT_ADAPTER
  // Convert to external command and dispatch
  ExternalCommand ext_cmd = convertToExternalCommand(mqtt_cmd);
  if (ext_cmd.isValid()) {
    bool success = dispatchMqttCommand(ext_cmd);
    if (success) {
      commands_processed_++;
    }
  } else {
    parse_errors_++;
    last_error_ = "Failed to convert MQTT command";
  }
  #else
  // Bridge to legacy handling based on topic type
  switch (mqtt_cmd.topic_type) {
    case MqttTopicType::SET_POWER:
      bridgeToLegacyPowerControl(mqtt_cmd);
      break;
    case MqttTopicType::SET_MODE:
      bridgeToLegacyModeControl(mqtt_cmd);
      break;
    case MqttTopicType::SET_TEMPERATURE:
      bridgeToLegacyTempControl(mqtt_cmd);
      break;
    case MqttTopicType::SET_FAN_SUPPLY:
    case MqttTopicType::SET_FAN_EXHAUST:
      bridgeToLegacyFanControl(mqtt_cmd);
      break;
    case MqttTopicType::SET_DEFROST_CONTROL:
      bridgeToLegacyDefrostControl(mqtt_cmd);
      break;
    case MqttTopicType::SET_DAMPER_CONTROL:
      bridgeToLegacyDamperControl(mqtt_cmd);
      break;
    default:
      // Other commands handled by existing legacy code
      break;
  }
  commands_processed_++;
  #endif
}

MqttTopicType MqttAdapter::parseTopicType(const String& topic) {
  if (topicEndsWith(topic, "set/power")) {
    return MqttTopicType::SET_POWER;
  } else if (topicEndsWith(topic, "set/mode")) {
    return MqttTopicType::SET_MODE;
  } else if (topicEndsWith(topic, "set/temperature")) {
    return MqttTopicType::SET_TEMPERATURE;
  } else if (topicEndsWith(topic, "set/custom_supply_speed")) {
    return MqttTopicType::SET_FAN_SUPPLY;
  } else if (topicEndsWith(topic, "set/custom_exhaust_speed")) {
    return MqttTopicType::SET_FAN_EXHAUST;
  } else if (topicEndsWith(topic, "set/defrost_control")) {
    return MqttTopicType::SET_DEFROST_CONTROL;
  } else if (topicEndsWith(topic, "set/damper_control")) {
    return MqttTopicType::SET_DAMPER_CONTROL;
  } else if (topicEndsWith(topic, "set/airflow_percent")) {
    return MqttTopicType::SET_AIRFLOW_PERCENT;
  } else if (topicEndsWith(topic, "set/airflow_diff")) {
    return MqttTopicType::SET_AIRFLOW_DIFF;
  } else if (topic.indexOf("set/humidity_target") >= 0) {
    return MqttTopicType::SET_HUMIDITY_TARGET;
  } else if (topicEndsWith(topic, "set/humidity_mode")) {
    return MqttTopicType::SET_HUMIDITY_MODE;
  } else if (topic.indexOf("sensors/humidity/") >= 0) {
    return MqttTopicType::SENSOR_HUMIDITY;
  } else if (topic.indexOf("sensors/temperature/") >= 0) {
    return MqttTopicType::SENSOR_TEMPERATURE;
  }
  
  return MqttTopicType::UNKNOWN_TOPIC;
}

ExternalCommand MqttAdapter::convertToExternalCommand(const MqttCommand& mqtt_cmd) {
  ExternalCommand cmd(CommandSource::MQTT_HA, CommandType::UNKNOWN);
  cmd.setRawData(mqtt_cmd.full_topic.c_str());
  
  switch (mqtt_cmd.topic_type) {
    case MqttTopicType::SET_POWER:
      if (mqtt_cmd.message == "ON") {
        cmd.type = CommandType::POWER_ON;
      } else if (mqtt_cmd.message == "OFF") {
        cmd.type = CommandType::POWER_OFF;
      }
      break;
      
    case MqttTopicType::SET_MODE:
      if (mqtt_cmd.message == "heat") {
        cmd.type = CommandType::MODE_HEAT;
      } else if (mqtt_cmd.message == "cool") {
        cmd.type = CommandType::MODE_COOL;
      }
      break;
      
    case MqttTopicType::SET_TEMPERATURE:
      cmd.type = CommandType::SET_TARGET_TEMP;
      cmd.value = CommandValue(static_cast<int>(mqtt_cmd.message.toInt()));
      break;
      
    case MqttTopicType::SET_FAN_SUPPLY:
      cmd.type = CommandType::SET_FAN_SUPPLY;
      cmd.value = CommandValue(static_cast<int>(mqtt_cmd.message.toInt()));
      break;
      
    case MqttTopicType::SET_FAN_EXHAUST:
      cmd.type = CommandType::SET_FAN_EXHAUST;
      cmd.value = CommandValue(static_cast<int>(mqtt_cmd.message.toInt()));
      break;
      
    case MqttTopicType::SET_DEFROST_CONTROL:
      if (mqtt_cmd.message == "ON") {
        cmd.type = CommandType::DEFROST_START;
      } else if (mqtt_cmd.message == "OFF") {
        cmd.type = CommandType::DEFROST_STOP;
      }
      break;
      
    case MqttTopicType::SET_DAMPER_CONTROL:
      if (mqtt_cmd.message == "OPEN") {
        cmd.type = CommandType::DAMPER_OPEN;
      } else if (mqtt_cmd.message == "CLOSED") {
        cmd.type = CommandType::DAMPER_CLOSE;
      }
      break;
      
    case MqttTopicType::SET_AIRFLOW_PERCENT:
      cmd.type = CommandType::SET_AIRFLOW_PERCENT;
      cmd.value = CommandValue(static_cast<int>(mqtt_cmd.message.toInt()));
      break;
      
    case MqttTopicType::SET_HUMIDITY_TARGET:
      cmd.type = CommandType::SET_HUMIDITY_TARGET;
      cmd.value = CommandValue(mqtt_cmd.message.toFloat());
      break;
      
    default:
      // Keep as UNKNOWN
      break;
  }
  
  return cmd;
}

// Legacy bridge functions (when FF_S2_MQTT_ADAPTER is disabled)

void MqttAdapter::bridgeToLegacyPowerControl(const MqttCommand& cmd) {
  bool old_value = SET_ON;
  
  if (cmd.message == "ON") {
    SET_ON = true;
  } else if (cmd.message == "OFF") {
    SET_ON = false;
  }
  
  #if FF_S2_TRACE_COMPARE
  ExternalCommand trace_cmd(CommandSource::MQTT_HA, 
                           cmd.message == "ON" ? CommandType::POWER_ON : CommandType::POWER_OFF);
  traceLegacyChange("SET_ON", old_value ? "true" : "false", SET_ON ? "true" : "false", trace_cmd);
  #endif
}

void MqttAdapter::bridgeToLegacyModeControl(const MqttCommand& cmd) {
  int old_value = modeHP;
  
  if (cmd.message == "heat") {
    modeHP = 1;
  } else if (cmd.message == "cool") {
    modeHP = 2;
  }
  
  #if FF_S2_TRACE_COMPARE
  ExternalCommand trace_cmd(CommandSource::MQTT_HA, 
                           cmd.message == "heat" ? CommandType::MODE_HEAT : CommandType::MODE_COOL);
  traceLegacyChange("modeHP", String(old_value).c_str(), String(modeHP).c_str(), trace_cmd);
  #endif
}

void MqttAdapter::bridgeToLegacyTempControl(const MqttCommand& cmd) {
  int old_value = T_goal;
  T_goal = cmd.message.toInt();
  
  // Also update regulator setpoint if available
  // regulator.setpoint = T_goal;  // Uncomment when regulator is available
  
  #if FF_S2_TRACE_COMPARE
  ExternalCommand trace_cmd(CommandSource::MQTT_HA, CommandType::SET_TARGET_TEMP);
  traceLegacyChange("T_goal", String(old_value).c_str(), String(T_goal).c_str(), trace_cmd);
  #endif
}

void MqttAdapter::bridgeToLegacyFanControl(const MqttCommand& cmd) {
  if (cmd.topic_type == MqttTopicType::SET_FAN_SUPPLY) {
    int old_value = fan_pr;
    fan_pr = cmd.message.toInt();
    
    #if FF_S2_TRACE_COMPARE
    ExternalCommand trace_cmd(CommandSource::MQTT_HA, CommandType::SET_FAN_SUPPLY);
    traceLegacyChange("fan_pr", String(old_value).c_str(), String(fan_pr).c_str(), trace_cmd);
    #endif
    
  } else if (cmd.topic_type == MqttTopicType::SET_FAN_EXHAUST) {
    int old_value = fan_v;
    fan_v = cmd.message.toInt();
    
    #if FF_S2_TRACE_COMPARE
    ExternalCommand trace_cmd(CommandSource::MQTT_HA, CommandType::SET_FAN_EXHAUST);
    traceLegacyChange("fan_v", String(old_value).c_str(), String(fan_v).c_str(), trace_cmd);
    #endif
  }
}

void MqttAdapter::bridgeToLegacyDefrostControl(const MqttCommand& cmd) {
  if (cmd.message == "ON") {
    // Call legacy defrost start with conditions check
    // This matches the logic from ha_integration.ino
    if (modeHP == 1) { // only in "heat"
      // Add condition checks here when available
      Ottaika_START();
    }
    
    #if FF_S2_TRACE_COMPARE
    ExternalCommand trace_cmd(CommandSource::MQTT_HA, CommandType::DEFROST_START);
    traceCommand(trace_cmd, "LEGACY_DEFROST_START_CALLED");
    #endif
    
  } else if (cmd.message == "OFF") {
    Ottaika_STOP();
    
    #if FF_S2_TRACE_COMPARE
    ExternalCommand trace_cmd(CommandSource::MQTT_HA, CommandType::DEFROST_STOP);
    traceCommand(trace_cmd, "LEGACY_DEFROST_STOP_CALLED");
    #endif
  }
}

void MqttAdapter::bridgeToLegacyDamperControl(const MqttCommand& cmd) {
  bool old_manual = manual_damper_control;
  bool old_state = manual_damper_state;
  
  if (cmd.message == "OPEN") {
    manual_damper_control = true;
    manual_damper_state = true;
  } else if (cmd.message == "CLOSED") {
    manual_damper_state = false;
    manual_damper_control = false;
  }
  
  sendDamperStatus();
  
  #if FF_S2_TRACE_COMPARE
  ExternalCommand trace_cmd(CommandSource::MQTT_HA, 
                           cmd.message == "OPEN" ? CommandType::DAMPER_OPEN : CommandType::DAMPER_CLOSE);
  traceLegacyChange("manual_damper_control", 
                   old_manual ? "true" : "false", 
                   manual_damper_control ? "true" : "false", trace_cmd);
  traceLegacyChange("manual_damper_state", 
                   old_state ? "true" : "false", 
                   manual_damper_state ? "true" : "false", trace_cmd);
  #endif
}

// Validation functions
bool MqttAdapter::validateCommand(const MqttCommand& cmd) {
  if (!cmd.valid) {
    last_error_ = "Invalid MQTT command";
    return false;
  }
  
  // Add specific validation rules
  switch (cmd.topic_type) {
    case MqttTopicType::SET_TEMPERATURE: {
      int temp = cmd.message.toInt();
      if (temp < -20 || temp > 50) {
        last_error_ = "Temperature out of range: " + cmd.message;
        return false;
      }
      break;
    }
    case MqttTopicType::SET_FAN_SUPPLY:
    case MqttTopicType::SET_FAN_EXHAUST: {
      int speed = cmd.message.toInt();
      if (speed < 0 || speed > 100) {
        last_error_ = "Fan speed out of range: " + cmd.message;
        return false;
      }
      break;
    }
    default:
      // No specific validation
      break;
  }
  
  return validateSystemState(cmd);
}

bool MqttAdapter::validateSystemState(const MqttCommand& cmd) {
  // Check system state constraints
  switch (cmd.topic_type) {
    case MqttTopicType::SET_DEFROST_CONTROL:
      if (cmd.message == "ON" && !SET_ON) {
        last_error_ = "Cannot start defrost when system is OFF";
        return false;
      }
      break;
    default:
      break;
  }
  
  return true;
}

// Publishing functions
bool MqttAdapter::publishStatus(const String& status) {
  return publishToTopic("status", status);
}

bool MqttAdapter::publishTemperature(float current_temp, float target_temp) {
  bool success = true;
  success &= publishToTopic("temperature/current", String(current_temp));
  success &= publishToTopic("temperature/target", String(target_temp));
  return success;
}

bool MqttAdapter::publishCompressorSpeed(int speed) {
  return publishToTopic("compressor/speed", String(speed));
}

bool MqttAdapter::publishPowerState(bool power_on) {
  return publishToTopic("power", power_on ? "ON" : "OFF");
}

bool MqttAdapter::publishMode(int mode) {
  String mode_str = (mode == 1) ? "heat" : "cool";
  return publishToTopic("mode", mode_str);
}

bool MqttAdapter::publishFanData(int supply_speed, int exhaust_speed, bool supply_on, bool exhaust_on) {
  bool success = true;
  success &= publishToTopic("fans/supply/speed", String(supply_speed));
  success &= publishToTopic("fans/exhaust/speed", String(exhaust_speed));
  success &= publishToTopic("fans/supply/state", supply_on ? "ON" : "OFF");
  success &= publishToTopic("fans/exhaust/state", exhaust_on ? "ON" : "OFF");
  return success;
}

bool MqttAdapter::publishDefrostData(bool active, const String& state) {
  bool success = true;
  success &= publishToTopic("defrost/active", active ? "ON" : "OFF");
  success &= publishToTopic("defrost/state", state);
  return success;
}

bool MqttAdapter::publishDamperStatus(bool is_open, bool manual_control) {
  bool success = true;
  success &= publishToTopic("dampers/state", is_open ? "OPEN" : "CLOSED");
  success &= publishToTopic("dampers/mode", manual_control ? "MANUAL" : "SDAR");
  return success;
}

// Helper functions
bool MqttAdapter::topicEndsWith(const String& topic, const char* suffix) {
  return topic.endsWith(suffix);
}

String MqttAdapter::getBaseTopic() {
  return String(mqttConfig.base_topic);
}

bool MqttAdapter::publishToTopic(const String& topic_suffix, const String& value) {
  if (!mqtt_client_ || !mqtt_client_->connected()) {
    last_error_ = "MQTT client not connected";
    return false;
  }
  
  String full_topic = getBaseTopic() + topic_suffix;
  bool success = mqtt_client_->publish(full_topic.c_str(), value.c_str());
  
  if (success) {
    publish_count_++;
  } else {
    last_error_ = "Failed to publish to " + full_topic;
  }
  
  return success;
}

// Legacy fallback is centralized in io_integration_hooks.cpp.