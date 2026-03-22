#include "external_command.h"

// Implementation file for ExternalCommand utilities
// Most functionality is in the header as inline methods

// Helper function to convert command type from string (for parsing)
CommandType parseCommandTypeFromString(const char* str) {
  if (!str) return CommandType::UNKNOWN;
  
  String s = String(str);
  s.toLowerCase();
  
  // UART command parsing
  if (s.startsWith("tempdata")) return CommandType::SENSOR_TEMP_DATA;
  if (s.startsWith("analogdata")) return CommandType::SENSOR_ANALOG_DATA;
  if (s.startsWith("digitaldata")) return CommandType::SENSOR_DIGITAL_DATA;
  if (s.startsWith("compressorsdata")) return CommandType::SENSOR_COMPRESSOR_DATA;
  
  // MQTT/Config command parsing
  if (s == "power_on" || s == "on") return CommandType::POWER_ON;
  if (s == "power_off" || s == "off") return CommandType::POWER_OFF;
  if (s == "heat") return CommandType::MODE_HEAT;
  if (s == "cool") return CommandType::MODE_COOL;
  if (s == "defrost_start") return CommandType::DEFROST_START;
  if (s == "defrost_stop") return CommandType::DEFROST_STOP;
  if (s == "damper_open") return CommandType::DAMPER_OPEN;
  if (s == "damper_close") return CommandType::DAMPER_CLOSE;
  
  // Config types
  if (s == "cust") return CommandType::CONFIG_CUSTOMER;
  if (s == "eng_soft") return CommandType::CONFIG_ENG_SOFT;
  if (s == "eng_hard") return CommandType::CONFIG_ENG_HARD;
  if (s == "heat_table") return CommandType::CONFIG_HEAT_TABLE;
  if (s == "cool_table") return CommandType::CONFIG_COOL_TABLE;
  
  return CommandType::UNKNOWN;
}

// Helper to convert control intent to command type mapping
ControlIntent mapCommandToIntent(const ExternalCommand& cmd) {
  switch (cmd.type) {
    case CommandType::POWER_ON:
      return ControlIntent::SYSTEM_START;
    case CommandType::POWER_OFF:
      return ControlIntent::SYSTEM_STOP;
    case CommandType::MODE_HEAT:
    case CommandType::MODE_COOL:
      return ControlIntent::SYSTEM_SET_MODE;
    case CommandType::SET_TARGET_TEMP:
      return ControlIntent::THERMAL_SET_TARGET;
    case CommandType::DEFROST_START:
      return ControlIntent::THERMAL_START_DEFROST;
    case CommandType::DEFROST_STOP:
      return ControlIntent::THERMAL_STOP_DEFROST;
    case CommandType::SET_FAN_SUPPLY:
    case CommandType::SET_FAN_EXHAUST:
    case CommandType::SET_AIRFLOW_PERCENT:
      return ControlIntent::AIRFLOW_SET_FANS;
    case CommandType::DAMPER_OPEN:
    case CommandType::DAMPER_CLOSE:
    case CommandType::DAMPER_AUTO:
      return ControlIntent::AIRFLOW_SET_DAMPERS;
    case CommandType::SET_EEV_POSITION:
      return ControlIntent::EQUIPMENT_SET_EEV;
    case CommandType::SET_RELAY_STATE:
      return ControlIntent::EQUIPMENT_SET_RELAYS;
    case CommandType::SET_ANALOG_OUTPUT:
      return ControlIntent::EQUIPMENT_SET_ANALOG;
    case CommandType::CONFIG_CUSTOMER:
    case CommandType::CONFIG_ENG_SOFT:
    case CommandType::CONFIG_ENG_HARD:
    case CommandType::CONFIG_HEAT_TABLE:
    case CommandType::CONFIG_COOL_TABLE:
      return ControlIntent::CONFIG_UPDATE;
    case CommandType::SENSOR_TEMP_DATA:
    case CommandType::SENSOR_ANALOG_DATA:
    case CommandType::SENSOR_DIGITAL_DATA:
    case CommandType::SENSOR_COMPRESSOR_DATA:
      return ControlIntent::SENSOR_UPDATE;
    default:
      return ControlIntent::UNKNOWN_INTENT;
  }
}

// Validation helper
bool validateCommand(const ExternalCommand& cmd, char* error_buffer, size_t buffer_size) {
  if (!cmd.isValid()) {
    if (error_buffer) {
      strncpy(error_buffer, "Invalid command type", buffer_size - 1);
      error_buffer[buffer_size - 1] = '\0';
    }
    return false;
  }
  
  // Add specific validation rules here
  switch (cmd.type) {
    case CommandType::SET_TARGET_TEMP:
      if (cmd.value.int_val < -20 || cmd.value.int_val > 50) {
        if (error_buffer) {
          snprintf(error_buffer, buffer_size, "Temperature %d out of range [-20,50]", cmd.value.int_val);
        }
        return false;
      }
      break;
      
    case CommandType::SET_FAN_SUPPLY:
    case CommandType::SET_FAN_EXHAUST:
      if (cmd.value.int_val < 0 || cmd.value.int_val > 100) {
        if (error_buffer) {
          snprintf(error_buffer, buffer_size, "Fan speed %d out of range [0,100]", cmd.value.int_val);
        }
        return false;
      }
      break;
      
    case CommandType::SET_EEV_POSITION:
      if (cmd.value.int_val < 0 || cmd.value.int_val > 500) {
        if (error_buffer) {
          snprintf(error_buffer, buffer_size, "EEV position %d out of range [0,500]", cmd.value.int_val);
        }
        return false;
      }
      break;
      
    default:
      // No specific validation needed
      break;
  }
  
  if (error_buffer) {
    error_buffer[0] = '\0';
  }
  return true;
}