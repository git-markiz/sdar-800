#include "sd_config_adapter.h"
#include "command_dispatcher.h"
#include "command_trace.h"
#include <GParser.h>

// External references to legacy global variables
extern bool SET_ON;
extern int T_goal, modeHP;
extern int Timer_to_server;
extern int T0_min, T2_min, T4_min, T6_max, T8_max;
extern int T3_T2_min, T3_T2_max, T6_T5_max;
extern int Timer_OttaikaSTART, Timer_OttaikaSTOP;
extern bool Permit_Ottaika_StartOnDeT, Permit_Ottaika_StartOnTimer;
extern int T2_onOttaika_max, ERV_mode;
extern int F1_max, F1_min, com_speed, fan_pr, fan_v;
extern int T0_min_to_Dogrev, comp2_timeout, flow_timeout;
extern bool TENs, dogrevT6;
extern bool isT0, isT1, isT2, isT3, isT4, isT5, isT6, isT7, isT8, isT9, isT10, isT11;
extern bool is_comp1, is_comp2, is_PLo;
extern int heat_table[49]; // 1-indexed array
extern int cool_table[49]; // 1-indexed array

// Legacy functions
extern void deleteFile(fs::FS &fs, const char * path);
extern void writeFile(fs::FS &fs, const char * path, const char * message);
extern bool readFile(fs::FS &fs, const char * path);
extern char file_to_char[2000]; // Legacy buffer for file reading

// Global adapter instance
SdConfigAdapter g_config_adapter;

SdConfigAdapter::SdConfigAdapter() 
  : configs_loaded_(0), configs_saved_(0), parse_errors_(0), sd_available_(false) {
}

void SdConfigAdapter::init() {
  configs_loaded_ = 0;
  configs_saved_ = 0;
  parse_errors_ = 0;
  last_error_ = "";
  
  // Check SD card availability
  sd_available_ = SD.begin(5);
  
  if (sd_available_) {
    Serial.println("SdConfigAdapter initialized - SD card available");
    // Optionally load all configs on init
    // loadAllConfigs();
  } else {
    Serial.println("SdConfigAdapter initialized - SD card not available");
    last_error_ = "SD card not available";
  }
}

bool SdConfigAdapter::loadAllConfigs() {
  if (!sd_available_) {
    last_error_ = "SD card not available";
    return false;
  }
  
  bool success = true;
  success &= loadConfig(ConfigFileType::CUSTOM);
  success &= loadConfig(ConfigFileType::ENG_SOFT);
  success &= loadConfig(ConfigFileType::ENG_HARD);
  success &= loadConfig(ConfigFileType::HEAT_TABLE);
  success &= loadConfig(ConfigFileType::COOL_TABLE);
  
  return success;
}

bool SdConfigAdapter::loadConfig(ConfigFileType type) {
  if (!sd_available_) {
    last_error_ = "SD card not available";
    return false;
  }
  
  String file_path = getConfigFilePath(type);
  if (!fileExists(file_path)) {
    // File doesn't exist - not an error, just no config to load
    return true;
  }
  
  String data = readConfigFile(type);
  if (data.length() == 0) {
    last_error_ = "Failed to read config file: " + file_path;
    return false;
  }
  
  bool parse_success = false;
  
  switch (type) {
    case ConfigFileType::CUSTOM:
      parse_success = parseCustomerConfig(data, customer_config_);
      if (parse_success) {
        #if FF_S2_CONFIG_ADAPTER
        ExternalCommand cmd = createConfigCommand(type, data);
        dispatchConfigCommand(cmd);
        #else
        bridgeToLegacyCustomerConfig(customer_config_);
        #endif
      }
      break;
      
    case ConfigFileType::ENG_SOFT:
      parse_success = parseEngineeringSoftConfig(data, eng_soft_config_);
      if (parse_success) {
        #if FF_S2_CONFIG_ADAPTER
        ExternalCommand cmd = createConfigCommand(type, data);
        dispatchConfigCommand(cmd);
        #else
        bridgeToLegacyEngineeringSoftConfig(eng_soft_config_);
        #endif
      }
      break;
      
    case ConfigFileType::ENG_HARD:
      parse_success = parseEngineeringHardConfig(data, eng_hard_config_);
      if (parse_success) {
        #if FF_S2_CONFIG_ADAPTER
        ExternalCommand cmd = createConfigCommand(type, data);
        dispatchConfigCommand(cmd);
        #else
        bridgeToLegacyEngineeringHardConfig(eng_hard_config_);
        #endif
      }
      break;
      
    case ConfigFileType::HEAT_TABLE:
      parse_success = parseTemperatureTable(data, heat_table_);
      if (parse_success) {
        #if FF_S2_CONFIG_ADAPTER
        ExternalCommand cmd = createConfigCommand(type, data);
        dispatchConfigCommand(cmd);
        #else
        bridgeToLegacyHeatTable(heat_table_);
        #endif
      }
      break;
      
    case ConfigFileType::COOL_TABLE:
      parse_success = parseTemperatureTable(data, cool_table_);
      if (parse_success) {
        #if FF_S2_CONFIG_ADAPTER
        ExternalCommand cmd = createConfigCommand(type, data);
        dispatchConfigCommand(cmd);
        #else
        bridgeToLegacyCoolTable(cool_table_);
        #endif
      }
      break;
      
    default:
      last_error_ = "Unknown config file type";
      return false;
  }
  
  if (parse_success) {
    configs_loaded_++;
  } else {
    parse_errors_++;
  }
  
  return parse_success;
}

bool SdConfigAdapter::saveConfig(ConfigFileType type, const String& data) {
  if (!sd_available_) {
    last_error_ = "SD card not available";
    return false;
  }
  
  String file_path = getConfigFilePath(type);
  
  // Delete existing file first
  deleteConfigFile(type);
  
  // Write new data
  bool success = writeConfigFile(type, data);
  
  if (success) {
    configs_saved_++;
    
    // Parse and apply the new configuration
    loadConfig(type);
  }
  
  return success;
}

// Parsing functions
bool SdConfigAdapter::parseCustomerConfig(const String& data, CustomerConfig& config) {
  // Expected format: "Cust;SET_ON;T_goal;modeHP;"
  int str_len = data.length() + 1;
  char char_array[str_len];
  data.toCharArray(char_array, str_len);
  
  GParser parser(char_array, ';');
  int field_count = parser.split();
  
  if (field_count < 4 || !parser.equals(0, "Cust")) {
    last_error_ = "Invalid customer config format";
    return false;
  }
  
  config.set_on = parser.getInt(1);
  config.t_goal = parser.getInt(2);
  config.mode_hp = parser.getInt(3);
  
  config.valid = validateCustomerConfig(config);
  return config.valid;
}

bool SdConfigAdapter::parseEngineeringSoftConfig(const String& data, EngineeringSoftConfig& config) {
  // Expected format: "Eng_Soft;Timer_to_server;T0_min;T2_min;...;dogrevT6;"
  int str_len = data.length() + 1;
  char char_array[str_len];
  data.toCharArray(char_array, str_len);
  
  GParser parser(char_array, ';');
  int field_count = parser.split();
  
  if (field_count < 27 || !parser.equals(0, "Eng_Soft")) {
    last_error_ = "Invalid engineering soft config format";
    return false;
  }
  
  config.timer_to_server = parser.getInt(1);
  config.t0_min = parser.getInt(2);
  config.t2_min = parser.getInt(3);
  config.t4_min = parser.getInt(4);
  config.t6_max = parser.getInt(5);
  config.t8_max = parser.getInt(6);
  config.t3_t2_min = parser.getInt(7);
  config.t3_t2_max = parser.getInt(8);
  config.t6_t5_max = parser.getInt(9);
  config.timer_ottaika_start = parser.getInt(10);
  config.timer_ottaika_stop = parser.getInt(11);
  config.permit_ottaika_start_on_det = parser.getInt(12);
  config.permit_ottaika_start_on_timer = parser.getInt(13);
  config.t2_on_ottaika_max = parser.getInt(14);
  config.erv_mode = parser.getInt(15);
  config.f1_max = parser.getInt(16);
  config.f1_min = parser.getInt(17);
  config.com_speed = parser.getInt(18);
  config.fan_pr = parser.getInt(19);
  config.fan_v = parser.getInt(20);
  config.t0_min_to_dogrev = parser.getInt(21);
  config.comp2_timeout = parser.getInt(22);
  config.flow_timeout = parser.getInt(23);
  config.tens = parser.getInt(24);
  config.dogrev_t6 = parser.getInt(25);
  
  config.valid = validateEngineeringSoftConfig(config);
  return config.valid;
}

bool SdConfigAdapter::parseEngineeringHardConfig(const String& data, EngineeringHardConfig& config) {
  // Expected format: "Eng_Hard;isT0;isT1;...;isT11;is_comp1;is_comp2;is_PLo;"
  int str_len = data.length() + 1;
  char char_array[str_len];
  data.toCharArray(char_array, str_len);
  
  GParser parser(char_array, ';');
  int field_count = parser.split();
  
  if (field_count < 17 || !parser.equals(0, "Eng_Hard")) {
    last_error_ = "Invalid engineering hard config format";
    return false;
  }
  
  for (int i = 0; i < 12; i++) {
    config.sensor_enables[i] = parser.getInt(i + 1);
  }
  
  config.is_comp1 = parser.getInt(13);
  config.is_comp2 = parser.getInt(14);
  config.is_plo = parser.getInt(15);
  
  config.valid = validateEngineeringHardConfig(config);
  return config.valid;
}

bool SdConfigAdapter::parseTemperatureTable(const String& data, TemperatureTable& table) {
  // Expected format: "Heat_Table;val1;val2;...;val48;" or "Cool_Table;val1;val2;...;val48;"
  int str_len = data.length() + 1;
  char char_array[str_len];
  data.toCharArray(char_array, str_len);
  
  GParser parser(char_array, ';');
  int field_count = parser.split();
  
  if (field_count < 50) { // Table name + 48 values + extra
    last_error_ = "Invalid temperature table format";
    return false;
  }
  
  if (!parser.equals(0, "Heat_Table") && !parser.equals(0, "Cool_Table")) {
    last_error_ = "Invalid temperature table header";
    return false;
  }
  
  for (int i = 0; i < 48; i++) {
    table.values[i] = parser.getInt(i + 1);
  }
  
  table.valid = validateTemperatureTable(table);
  return table.valid;
}

// Legacy bridge functions
void SdConfigAdapter::bridgeToLegacyCustomerConfig(const CustomerConfig& config) {
  if (!config.valid) return;
  
  bool old_set_on = SET_ON;
  int old_t_goal = T_goal;
  int old_mode_hp = modeHP;
  
  SET_ON = config.set_on;
  T_goal = config.t_goal;
  modeHP = config.mode_hp;
  
  // Update regulator setpoint if available
  // regulator.setpoint = T_goal;  // Uncomment when available
  
  #if FF_S2_TRACE_COMPARE
  ExternalCommand trace_cmd(CommandSource::SD_CONFIG, CommandType::CONFIG_CUSTOMER);
  traceLegacyChange("SET_ON", old_set_on ? "1" : "0", SET_ON ? "1" : "0", trace_cmd);
  traceLegacyChange("T_goal", String(old_t_goal).c_str(), String(T_goal).c_str(), trace_cmd);
  traceLegacyChange("modeHP", String(old_mode_hp).c_str(), String(modeHP).c_str(), trace_cmd);
  #endif
}

void SdConfigAdapter::bridgeToLegacyEngineeringSoftConfig(const EngineeringSoftConfig& config) {
  if (!config.valid) return;
  
  Timer_to_server = config.timer_to_server;
  T0_min = config.t0_min;
  T2_min = config.t2_min;
  T4_min = config.t4_min;
  T6_max = config.t6_max;
  T8_max = config.t8_max;
  T3_T2_min = config.t3_t2_min;
  T3_T2_max = config.t3_t2_max;
  T6_T5_max = config.t6_t5_max;
  Timer_OttaikaSTART = config.timer_ottaika_start;
  Timer_OttaikaSTOP = config.timer_ottaika_stop;
  Permit_Ottaika_StartOnDeT = config.permit_ottaika_start_on_det;
  Permit_Ottaika_StartOnTimer = config.permit_ottaika_start_on_timer;
  T2_onOttaika_max = config.t2_on_ottaika_max;
  ERV_mode = config.erv_mode;
  F1_max = config.f1_max;
  F1_min = config.f1_min;
  com_speed = config.com_speed;
  fan_pr = config.fan_pr;
  fan_v = config.fan_v;
  T0_min_to_Dogrev = config.t0_min_to_dogrev;
  comp2_timeout = config.comp2_timeout;
  flow_timeout = config.flow_timeout;
  TENs = config.tens;
  dogrevT6 = config.dogrev_t6;
  
  // Update regulator limits if available
  // regulator.setLimits(F1_min, F1_max);  // Uncomment when available
  
  #if FF_S2_TRACE_COMPARE
  ExternalCommand trace_cmd(CommandSource::SD_CONFIG, CommandType::CONFIG_ENG_SOFT);
  traceCommand(trace_cmd, "ENG_SOFT_CONFIG_APPLIED");
  #endif
}

void SdConfigAdapter::bridgeToLegacyEngineeringHardConfig(const EngineeringHardConfig& config) {
  if (!config.valid) return;
  
  isT0 = config.sensor_enables[0];
  isT1 = config.sensor_enables[1];
  isT2 = config.sensor_enables[2];
  isT3 = config.sensor_enables[3];
  isT4 = config.sensor_enables[4];
  isT5 = config.sensor_enables[5];
  isT6 = config.sensor_enables[6];
  isT7 = config.sensor_enables[7];
  isT8 = config.sensor_enables[8];
  isT9 = config.sensor_enables[9];
  isT10 = config.sensor_enables[10];
  isT11 = config.sensor_enables[11];
  
  is_comp1 = config.is_comp1;
  is_comp2 = config.is_comp2;
  is_PLo = config.is_plo;
  
  #if FF_S2_TRACE_COMPARE
  ExternalCommand trace_cmd(CommandSource::SD_CONFIG, CommandType::CONFIG_ENG_HARD);
  traceCommand(trace_cmd, "ENG_HARD_CONFIG_APPLIED");
  #endif
}

void SdConfigAdapter::bridgeToLegacyHeatTable(const TemperatureTable& table) {
  if (!table.valid) return;
  
  for (int i = 0; i < 48; i++) {
    heat_table[i + 1] = table.values[i]; // Legacy array is 1-indexed
  }
  
  #if FF_S2_TRACE_COMPARE
  ExternalCommand trace_cmd(CommandSource::SD_CONFIG, CommandType::CONFIG_HEAT_TABLE);
  traceCommand(trace_cmd, "HEAT_TABLE_CONFIG_APPLIED");
  #endif
}

void SdConfigAdapter::bridgeToLegacyCoolTable(const TemperatureTable& table) {
  if (!table.valid) return;
  
  for (int i = 0; i < 48; i++) {
    cool_table[i + 1] = table.values[i]; // Legacy array is 1-indexed
  }
  
  #if FF_S2_TRACE_COMPARE
  ExternalCommand trace_cmd(CommandSource::SD_CONFIG, CommandType::CONFIG_COOL_TABLE);
  traceCommand(trace_cmd, "COOL_TABLE_CONFIG_APPLIED");
  #endif
}

// File operations
String SdConfigAdapter::getConfigFilePath(ConfigFileType type) {
  switch (type) {
    case ConfigFileType::CUSTOM: return "/custom.txt";
    case ConfigFileType::ENG_SOFT: return "/eng_soft.txt";
    case ConfigFileType::ENG_HARD: return "/eng_hard.txt";
    case ConfigFileType::HEAT_TABLE: return "/heat_table.txt";
    case ConfigFileType::COOL_TABLE: return "/cool_table.txt";
    default: return "";
  }
}

bool SdConfigAdapter::fileExists(const String& path) {
  return SD.exists(path);
}

bool SdConfigAdapter::deleteConfigFile(ConfigFileType type) {
  String path = getConfigFilePath(type);
  deleteFile(SD, path.c_str());
  return true; // deleteFile doesn't return status
}

String SdConfigAdapter::readConfigFile(ConfigFileType type) {
  String path = getConfigFilePath(type);
  
  if (readFile(SD, path.c_str())) {
    return String(file_to_char);
  }
  
  return "";
}

bool SdConfigAdapter::writeConfigFile(ConfigFileType type, const String& data) {
  String path = getConfigFilePath(type);
  writeFile(SD, path.c_str(), data.c_str());
  return true; // writeFile doesn't return status
}

// Command creation
ExternalCommand SdConfigAdapter::createConfigCommand(ConfigFileType type, const String& raw_data) {
  CommandType cmd_type = CommandType::UNKNOWN;
  
  switch (type) {
    case ConfigFileType::CUSTOM:
      cmd_type = CommandType::CONFIG_CUSTOMER;
      break;
    case ConfigFileType::ENG_SOFT:
      cmd_type = CommandType::CONFIG_ENG_SOFT;
      break;
    case ConfigFileType::ENG_HARD:
      cmd_type = CommandType::CONFIG_ENG_HARD;
      break;
    case ConfigFileType::HEAT_TABLE:
      cmd_type = CommandType::CONFIG_HEAT_TABLE;
      break;
    case ConfigFileType::COOL_TABLE:
      cmd_type = CommandType::CONFIG_COOL_TABLE;
      break;
    default:
      break;
  }
  
  ExternalCommand cmd(CommandSource::SD_CONFIG, cmd_type);
  cmd.setRawData(raw_data.c_str());
  
  return cmd;
}

// Validation functions
bool SdConfigAdapter::validateCustomerConfig(const CustomerConfig& config) {
  if (config.t_goal < -20 || config.t_goal > 50) {
    last_error_ = "T_goal out of range: " + String(config.t_goal);
    return false;
  }
  
  if (config.mode_hp < 1 || config.mode_hp > 2) {
    last_error_ = "modeHP out of range: " + String(config.mode_hp);
    return false;
  }
  
  return true;
}

bool SdConfigAdapter::validateEngineeringSoftConfig(const EngineeringSoftConfig& config) {
  // Add validation rules for engineering soft config
  if (config.timer_to_server < 1 || config.timer_to_server > 3600) {
    last_error_ = "timer_to_server out of range: " + String(config.timer_to_server);
    return false;
  }
  
  if (config.fan_pr < 0 || config.fan_pr > 100) {
    last_error_ = "fan_pr out of range: " + String(config.fan_pr);
    return false;
  }
  
  if (config.fan_v < 0 || config.fan_v > 100) {
    last_error_ = "fan_v out of range: " + String(config.fan_v);
    return false;
  }
  
  return true;
}

bool SdConfigAdapter::validateEngineeringHardConfig(const EngineeringHardConfig& config) {
  // Basic validation - all boolean values are valid
  return true;
}

bool SdConfigAdapter::validateTemperatureTable(const TemperatureTable& table) {
  // Check for reasonable temperature values
  for (int i = 0; i < 48; i++) {
    if (table.values[i] < -50 || table.values[i] > 100) {
      last_error_ = "Temperature table value out of range at index " + String(i) + ": " + String(table.values[i]);
      return false;
    }
  }
  
  return true;
}

// Legacy fallback is centralized in io_integration_hooks.cpp.