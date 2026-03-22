#ifndef EXTERNAL_COMMAND_H
#define EXTERNAL_COMMAND_H

#include <Arduino.h>

// Unified external command types
enum class CommandSource {
  UART_MEGA,    // Commands from UART/Serial2 (MEGA)
  MQTT_HA,      // Commands from MQTT/Home Assistant
  SD_CONFIG,    // Commands from SD card configuration files
  HTTP_SERVER,  // Commands from HTTP server responses
  BLE,          // Commands from BLE interface
  INTERNAL      // Internal system commands
};

enum class CommandType {
  // System control
  POWER_ON,
  POWER_OFF,
  MODE_HEAT,
  MODE_COOL,
  
  // Temperature control
  SET_TARGET_TEMP,
  
  // Fan control
  SET_FAN_SUPPLY,
  SET_FAN_EXHAUST,
  
  // Defrost control
  DEFROST_START,
  DEFROST_STOP,
  
  // EEV control
  SET_EEV_POSITION,
  
  // Relay control
  SET_RELAY_STATE,
  
  // Analog output control
  SET_ANALOG_OUTPUT,
  
  // Configuration
  CONFIG_CUSTOMER,
  CONFIG_ENG_SOFT,
  CONFIG_ENG_HARD,
  CONFIG_HEAT_TABLE,
  CONFIG_COOL_TABLE,
  
  // Sensor data (from UART)
  SENSOR_TEMP_DATA,
  SENSOR_ANALOG_DATA,
  SENSOR_DIGITAL_DATA,
  SENSOR_COMPRESSOR_DATA,
  
  // Damper control
  DAMPER_OPEN,
  DAMPER_CLOSE,
  DAMPER_AUTO,
  
  // Airflow control
  SET_AIRFLOW_MODE,
  SET_AIRFLOW_PERCENT,
  
  // Humidity control
  SET_HUMIDITY_TARGET,
  SET_HUMIDITY_MODE,
  
  // Unknown/invalid command
  UNKNOWN
};

struct CommandValue {
  union {
    bool bool_val;
    int int_val;
    float float_val;
    char str_val[64];
  };
  
  CommandValue() : int_val(0) {}
  CommandValue(bool val) : bool_val(val) {}
  CommandValue(int val) : int_val(val) {}
  CommandValue(float val) : float_val(val) {}
  CommandValue(const char* val) { 
    strncpy(str_val, val, sizeof(str_val) - 1);
    str_val[sizeof(str_val) - 1] = '\0';
  }
};

struct ExternalCommand {
  CommandSource source;
  CommandType type;
  CommandValue value;
  CommandValue secondary_value;  // For commands needing two values
  uint32_t timestamp_ms;
  char raw_data[128];           // Original raw command for debugging
  
  ExternalCommand() : source(CommandSource::INTERNAL), 
                     type(CommandType::UNKNOWN), 
                     timestamp_ms(0) {
    raw_data[0] = '\0';
  }
  
  ExternalCommand(CommandSource src, CommandType cmd_type, 
                 CommandValue val = CommandValue(), 
                 CommandValue sec_val = CommandValue()) 
    : source(src), type(cmd_type), value(val), secondary_value(sec_val),
      timestamp_ms(millis()) {
    raw_data[0] = '\0';
  }
  
  // Set raw data for debugging/tracing
  void setRawData(const char* raw) {
    if (raw) {
      strncpy(raw_data, raw, sizeof(raw_data) - 1);
      raw_data[sizeof(raw_data) - 1] = '\0';
    }
  }
  
  // Validation helpers
  bool isValid() const {
    return type != CommandType::UNKNOWN;
  }
  
  bool requiresSystemOn() const {
    switch (type) {
      case CommandType::MODE_HEAT:
      case CommandType::MODE_COOL:
      case CommandType::SET_TARGET_TEMP:
      case CommandType::DEFROST_START:
        return true;
      default:
        return false;
    }
  }
  
  const char* getSourceName() const {
    switch (source) {
      case CommandSource::UART_MEGA: return "UART";
      case CommandSource::MQTT_HA: return "MQTT";
      case CommandSource::SD_CONFIG: return "SD";
      case CommandSource::HTTP_SERVER: return "HTTP";
      case CommandSource::BLE: return "BLE";
      case CommandSource::INTERNAL: return "INTERNAL";
      default: return "UNKNOWN";
    }
  }
  
  const char* getTypeName() const {
    switch (type) {
      case CommandType::POWER_ON: return "POWER_ON";
      case CommandType::POWER_OFF: return "POWER_OFF";
      case CommandType::MODE_HEAT: return "MODE_HEAT";
      case CommandType::MODE_COOL: return "MODE_COOL";
      case CommandType::SET_TARGET_TEMP: return "SET_TARGET_TEMP";
      case CommandType::SET_FAN_SUPPLY: return "SET_FAN_SUPPLY";
      case CommandType::SET_FAN_EXHAUST: return "SET_FAN_EXHAUST";
      case CommandType::DEFROST_START: return "DEFROST_START";
      case CommandType::DEFROST_STOP: return "DEFROST_STOP";
      case CommandType::SET_EEV_POSITION: return "SET_EEV_POSITION";
      case CommandType::SET_RELAY_STATE: return "SET_RELAY_STATE";
      case CommandType::CONFIG_CUSTOMER: return "CONFIG_CUSTOMER";
      case CommandType::CONFIG_ENG_SOFT: return "CONFIG_ENG_SOFT";
      case CommandType::CONFIG_ENG_HARD: return "CONFIG_ENG_HARD";
      case CommandType::SENSOR_TEMP_DATA: return "SENSOR_TEMP_DATA";
      case CommandType::SENSOR_ANALOG_DATA: return "SENSOR_ANALOG_DATA";
      case CommandType::DAMPER_OPEN: return "DAMPER_OPEN";
      case CommandType::DAMPER_CLOSE: return "DAMPER_CLOSE";
      case CommandType::SET_AIRFLOW_PERCENT: return "SET_AIRFLOW_PERCENT";
      case CommandType::SET_HUMIDITY_TARGET: return "SET_HUMIDITY_TARGET";
      default: return "UNKNOWN";
    }
  }
};

// Control intent - higher level abstraction for domain actions
enum class ControlIntent {
  // System state changes
  SYSTEM_START,
  SYSTEM_STOP,
  SYSTEM_SET_MODE,
  
  // Thermal control
  THERMAL_SET_TARGET,
  THERMAL_START_DEFROST,
  THERMAL_STOP_DEFROST,
  
  // Airflow control
  AIRFLOW_SET_FANS,
  AIRFLOW_SET_DAMPERS,
  
  // Equipment control
  EQUIPMENT_SET_EEV,
  EQUIPMENT_SET_RELAYS,
  EQUIPMENT_SET_ANALOG,
  
  // Configuration updates
  CONFIG_UPDATE,
  
  // Sensor data updates
  SENSOR_UPDATE,
  
  // Safety/protection
  SAFETY_FAULT,
  SAFETY_CLEAR,
  
  UNKNOWN_INTENT
};

struct ControlIntentData {
  ControlIntent intent;
  ExternalCommand original_command;
  bool validated;
  char validation_error[64];
  
  ControlIntentData() : intent(ControlIntent::UNKNOWN_INTENT), 
                       validated(false) {
    validation_error[0] = '\0';
  }
  
  ControlIntentData(ControlIntent intent_type, const ExternalCommand& cmd)
    : intent(intent_type), original_command(cmd), validated(false) {
    validation_error[0] = '\0';
  }
  
  void setValidationError(const char* error) {
    if (error) {
      strncpy(validation_error, error, sizeof(validation_error) - 1);
      validation_error[sizeof(validation_error) - 1] = '\0';
    }
    validated = false;
  }
  
  void markValid() {
    validated = true;
    validation_error[0] = '\0';
  }
};

#endif // EXTERNAL_COMMAND_H