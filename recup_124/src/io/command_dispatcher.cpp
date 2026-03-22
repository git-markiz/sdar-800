#include "command_dispatcher.h"
#include "command_trace.h"

// Global dispatcher instance
CommandDispatcher g_command_dispatcher;

CommandDispatcher::CommandDispatcher() 
  : processed_count_(0), failed_count_(0), validation_failures_(0), custom_handler_count_(0) {
}

void CommandDispatcher::init() {
  // Initialize dispatcher
  resetStats();
  custom_handler_count_ = 0;
  
  Serial.println("CommandDispatcher initialized");
}

bool CommandDispatcher::dispatch(const ExternalCommand& cmd) {
  processed_count_++;
  
  // Trace command if enabled
  #if FF_S2_TRACE_COMPARE
  traceCommand(cmd, "DISPATCH_START");
  #endif
  
  // Validate command
  if (!validateCommand(cmd)) {
    validation_failures_++;
    failed_count_++;
    
    #if FF_S2_TRACE_COMPARE
    traceCommand(cmd, "VALIDATION_FAILED");
    #endif
    
    return false;
  }
  
  // Check for custom handler first
  CommandHandler custom_handler = findCustomHandler(cmd.type);
  if (custom_handler) {
    bool result = custom_handler(cmd);
    
    #if FF_S2_TRACE_COMPARE
    traceCommand(cmd, result ? "CUSTOM_HANDLER_SUCCESS" : "CUSTOM_HANDLER_FAILED");
    #endif
    
    if (!result) failed_count_++;
    return result;
  }
  
  // Route to appropriate category handler
  bool result = false;
  
  switch (cmd.type) {
    // System commands
    case CommandType::POWER_ON:
    case CommandType::POWER_OFF:
    case CommandType::MODE_HEAT:
    case CommandType::MODE_COOL:
      result = handleSystemCommand(cmd);
      break;
      
    // Thermal commands
    case CommandType::SET_TARGET_TEMP:
    case CommandType::DEFROST_START:
    case CommandType::DEFROST_STOP:
      result = handleThermalCommand(cmd);
      break;
      
    // Airflow commands
    case CommandType::SET_FAN_SUPPLY:
    case CommandType::SET_FAN_EXHAUST:
    case CommandType::DAMPER_OPEN:
    case CommandType::DAMPER_CLOSE:
    case CommandType::DAMPER_AUTO:
    case CommandType::SET_AIRFLOW_PERCENT:
      result = handleAirflowCommand(cmd);
      break;
      
    // Equipment commands
    case CommandType::SET_EEV_POSITION:
    case CommandType::SET_RELAY_STATE:
    case CommandType::SET_ANALOG_OUTPUT:
      result = handleEquipmentCommand(cmd);
      break;
      
    // Configuration commands
    case CommandType::CONFIG_CUSTOMER:
    case CommandType::CONFIG_ENG_SOFT:
    case CommandType::CONFIG_ENG_HARD:
    case CommandType::CONFIG_HEAT_TABLE:
    case CommandType::CONFIG_COOL_TABLE:
      result = handleConfigCommand(cmd);
      break;
      
    // Sensor commands
    case CommandType::SENSOR_TEMP_DATA:
    case CommandType::SENSOR_ANALOG_DATA:
    case CommandType::SENSOR_DIGITAL_DATA:
    case CommandType::SENSOR_COMPRESSOR_DATA:
      result = handleSensorCommand(cmd);
      break;
      
    default:
      Serial.println("Unknown command type in dispatcher");
      result = false;
      break;
  }
  
  #if FF_S2_TRACE_COMPARE
  traceCommand(cmd, result ? "DISPATCH_SUCCESS" : "DISPATCH_FAILED");
  #endif
  
  if (!result) failed_count_++;
  return result;
}

bool CommandDispatcher::handleSystemCommand(const ExternalCommand& cmd) {
  switch (cmd.type) {
    case CommandType::POWER_ON:
      return bridgeToLegacyPowerControl(cmd);
    case CommandType::POWER_OFF:
      return bridgeToLegacyPowerControl(cmd);
    case CommandType::MODE_HEAT:
    case CommandType::MODE_COOL:
      return bridgeToLegacyModeControl(cmd);
    default:
      return false;
  }
}

bool CommandDispatcher::handleThermalCommand(const ExternalCommand& cmd) {
  switch (cmd.type) {
    case CommandType::SET_TARGET_TEMP:
      return bridgeToLegacyTempControl(cmd);
    case CommandType::DEFROST_START:
    case CommandType::DEFROST_STOP:
      return bridgeToLegacyDefrostControl(cmd);
    default:
      return false;
  }
}

bool CommandDispatcher::handleAirflowCommand(const ExternalCommand& cmd) {
  switch (cmd.type) {
    case CommandType::SET_FAN_SUPPLY:
    case CommandType::SET_FAN_EXHAUST:
      return bridgeToLegacyFanControl(cmd);
    case CommandType::DAMPER_OPEN:
    case CommandType::DAMPER_CLOSE:
    case CommandType::DAMPER_AUTO:
      return bridgeToLegacyDamperControl(cmd);
    default:
      return false;
  }
}

bool CommandDispatcher::handleEquipmentCommand(const ExternalCommand& cmd) {
  // For now, just log - equipment control will be implemented in later sprints
  Serial.print("Equipment command: ");
  Serial.println(cmd.getTypeName());
  return true;
}

bool CommandDispatcher::handleConfigCommand(const ExternalCommand& cmd) {
  return bridgeToLegacyConfigParsing(cmd);
}

bool CommandDispatcher::handleSensorCommand(const ExternalCommand& cmd) {
  // Sensor commands are typically handled by UART adapter
  // For now, just acknowledge receipt
  Serial.print("Sensor command: ");
  Serial.println(cmd.getTypeName());
  return true;
}

// Legacy bridge implementations
bool CommandDispatcher::bridgeToLegacyPowerControl(const ExternalCommand& cmd) {
  bool old_value = SET_ON;
  
  switch (cmd.type) {
    case CommandType::POWER_ON:
      SET_ON = true;
      break;
    case CommandType::POWER_OFF:
      SET_ON = false;
      break;
    default:
      return false;
  }
  
  #if FF_S2_TRACE_COMPARE
  traceLegacyChange("SET_ON", old_value ? "true" : "false", SET_ON ? "true" : "false", cmd);
  #endif
  
  return true;
}

bool CommandDispatcher::bridgeToLegacyModeControl(const ExternalCommand& cmd) {
  int old_value = modeHP;
  
  switch (cmd.type) {
    case CommandType::MODE_HEAT:
      modeHP = 1;
      break;
    case CommandType::MODE_COOL:
      modeHP = 2;
      break;
    default:
      return false;
  }
  
  #if FF_S2_TRACE_COMPARE
  traceLegacyChange("modeHP", String(old_value).c_str(), String(modeHP).c_str(), cmd);
  #endif
  
  return true;
}

bool CommandDispatcher::bridgeToLegacyTempControl(const ExternalCommand& cmd) {
  if (cmd.type != CommandType::SET_TARGET_TEMP) return false;
  
  int old_value = T_goal;
  T_goal = cmd.value.int_val;
  
  // Also update regulator setpoint if available
  // regulator.setpoint = T_goal;  // Uncomment when regulator is available
  
  #if FF_S2_TRACE_COMPARE
  traceLegacyChange("T_goal", String(old_value).c_str(), String(T_goal).c_str(), cmd);
  #endif
  
  return true;
}

bool CommandDispatcher::bridgeToLegacyFanControl(const ExternalCommand& cmd) {
  switch (cmd.type) {
    case CommandType::SET_FAN_SUPPLY: {
      int old_value = fan_pr;
      fan_pr = cmd.value.int_val;
      
      #if FF_S2_TRACE_COMPARE
      traceLegacyChange("fan_pr", String(old_value).c_str(), String(fan_pr).c_str(), cmd);
      #endif
      
      return true;
    }
    case CommandType::SET_FAN_EXHAUST: {
      int old_value = fan_v;
      fan_v = cmd.value.int_val;
      
      #if FF_S2_TRACE_COMPARE
      traceLegacyChange("fan_v", String(old_value).c_str(), String(fan_v).c_str(), cmd);
      #endif
      
      return true;
    }
    default:
      return false;
  }
}

bool CommandDispatcher::bridgeToLegacyDefrostControl(const ExternalCommand& cmd) {
  switch (cmd.type) {
    case CommandType::DEFROST_START:
      Ottaika_START();
      
      #if FF_S2_TRACE_COMPARE
      traceCommand(cmd, "LEGACY_DEFROST_START_CALLED");
      #endif
      
      return true;
      
    case CommandType::DEFROST_STOP:
      Ottaika_STOP();
      
      #if FF_S2_TRACE_COMPARE
      traceCommand(cmd, "LEGACY_DEFROST_STOP_CALLED");
      #endif
      
      return true;
      
    default:
      return false;
  }
}

bool CommandDispatcher::bridgeToLegacyDamperControl(const ExternalCommand& cmd) {
  bool old_manual = manual_damper_control;
  bool old_state = manual_damper_state;
  
  switch (cmd.type) {
    case CommandType::DAMPER_OPEN:
      manual_damper_control = true;
      manual_damper_state = true;
      break;
    case CommandType::DAMPER_CLOSE:
      manual_damper_state = false;
      manual_damper_control = false;
      break;
    case CommandType::DAMPER_AUTO:
      manual_damper_control = false;
      break;
    default:
      return false;
  }
  
  // Call legacy function to send status
  // sendDamperStatus();  // Uncomment when available
  
  #if FF_S2_TRACE_COMPARE
  traceLegacyChange("manual_damper_control", 
                   old_manual ? "true" : "false", 
                   manual_damper_control ? "true" : "false", cmd);
  traceLegacyChange("manual_damper_state", 
                   old_state ? "true" : "false", 
                   manual_damper_state ? "true" : "false", cmd);
  #endif
  
  return true;
}

bool CommandDispatcher::bridgeToLegacyConfigParsing(const ExternalCommand& cmd) {
  // Convert command back to legacy format and call ParseSet
  if (strlen(cmd.raw_data) > 0) {
    extern void ParseSet(char* Set_array);
    char* mutable_data = const_cast<char*>(cmd.raw_data);
    
    #if FF_S2_TRACE_COMPARE
    traceCommand(cmd, "LEGACY_PARSESET_CALLED");
    #endif
    
    // Call legacy parsing function
    ParseSet(mutable_data);
    
    return true;
  }
  
  return false;
}

bool CommandDispatcher::validateCommand(const ExternalCommand& cmd) {
  if (!cmd.isValid()) {
    return false;
  }
  
  // Add system state validation
  return validateSystemState(cmd);
}

bool CommandDispatcher::validateSystemState(const ExternalCommand& cmd) {
  // Check if command requires system to be on
  if (cmd.requiresSystemOn() && !SET_ON) {
    Serial.println("Command requires system ON but system is OFF");
    return false;
  }
  
  // Add more validation rules here
  return true;
}

void CommandDispatcher::registerHandler(CommandType type, CommandHandler handler) {
  if (custom_handler_count_ < MAX_CUSTOM_HANDLERS) {
    custom_handlers_[custom_handler_count_].type = type;
    custom_handlers_[custom_handler_count_].handler = handler;
    custom_handler_count_++;
  }
}

CommandHandler CommandDispatcher::findCustomHandler(CommandType type) {
  for (int i = 0; i < custom_handler_count_; i++) {
    if (custom_handlers_[i].type == type) {
      return custom_handlers_[i].handler;
    }
  }
  return nullptr;
}

void CommandDispatcher::resetStats() {
  processed_count_ = 0;
  failed_count_ = 0;
  validation_failures_ = 0;
}

// Convenience functions
bool dispatchUartCommand(const ExternalCommand& cmd) {
  #if FF_S2_UNIFIED_DISPATCH
  return g_command_dispatcher.dispatch(cmd);
  #else
  // Legacy path - commands handled directly by existing code
  return true;
  #endif
}

bool dispatchMqttCommand(const ExternalCommand& cmd) {
  #if FF_S2_UNIFIED_DISPATCH
  return g_command_dispatcher.dispatch(cmd);
  #else
  // Legacy path - commands handled directly by existing MQTT callback
  return true;
  #endif
}

bool dispatchConfigCommand(const ExternalCommand& cmd) {
  #if FF_S2_UNIFIED_DISPATCH
  return g_command_dispatcher.dispatch(cmd);
  #else
  // Legacy path - commands handled directly by existing config parsing
  return true;
  #endif
}