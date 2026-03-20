#ifndef SD_CONFIG_ADAPTER_H
#define SD_CONFIG_ADAPTER_H

#include <Arduino.h>
#include <FS.h>
#include <SD.h>
#include "external_command.h"
#include "io_feature_flags.h"

// Configuration file types
enum class ConfigFileType {
  CUSTOM,      // /custom.txt - Customer settings
  ENG_SOFT,    // /eng_soft.txt - Engineering software settings
  ENG_HARD,    // /eng_hard.txt - Engineering hardware settings
  HEAT_TABLE,  // /heat_table.txt - Heat table
  COOL_TABLE,  // /cool_table.txt - Cool table
  UNKNOWN
};

// Configuration data structures
struct CustomerConfig {
  int set_on;
  int t_goal;
  int mode_hp;
  bool valid;
  
  CustomerConfig() : set_on(0), t_goal(30), mode_hp(1), valid(false) {}
};

struct EngineeringSoftConfig {
  int timer_to_server;
  int t0_min, t2_min, t4_min;
  int t6_max, t8_max;
  int t3_t2_min, t3_t2_max;
  int t6_t5_max;
  int timer_ottaika_start, timer_ottaika_stop;
  bool permit_ottaika_start_on_det, permit_ottaika_start_on_timer;
  int t2_on_ottaika_max;
  int erv_mode;
  int f1_max, f1_min;
  int com_speed;
  int fan_pr, fan_v;
  int t0_min_to_dogrev;
  int comp2_timeout;
  int flow_timeout;
  bool tens;
  bool dogrev_t6;
  bool valid;
  
  EngineeringSoftConfig() : timer_to_server(10), t0_min(0), t2_min(0), t4_min(0),
                           t6_max(0), t8_max(0), t3_t2_min(0), t3_t2_max(0), t6_t5_max(0),
                           timer_ottaika_start(0), timer_ottaika_stop(0),
                           permit_ottaika_start_on_det(false), permit_ottaika_start_on_timer(false),
                           t2_on_ottaika_max(0), erv_mode(0), f1_max(0), f1_min(0),
                           com_speed(0), fan_pr(50), fan_v(50), t0_min_to_dogrev(0),
                           comp2_timeout(10), flow_timeout(10), tens(false), dogrev_t6(false),
                           valid(false) {}
};

struct EngineeringHardConfig {
  bool sensor_enables[12]; // isT0 to isT11
  bool is_comp1, is_comp2;
  bool is_plo;
  bool valid;
  
  EngineeringHardConfig() : is_comp1(true), is_comp2(false), is_plo(false), valid(false) {
    for (int i = 0; i < 12; i++) {
      sensor_enables[i] = true;
    }
  }
};

struct TemperatureTable {
  int values[48];  // 48 temperature values
  bool valid;
  
  TemperatureTable() : valid(false) {
    for (int i = 0; i < 48; i++) {
      values[i] = 0;
    }
  }
};

// SD Config Adapter class
class SdConfigAdapter {
public:
  SdConfigAdapter();
  
  // Initialize adapter
  void init();
  
  // Load configuration files
  bool loadAllConfigs();
  bool loadConfig(ConfigFileType type);
  
  // Save configuration files
  bool saveConfig(ConfigFileType type, const String& data);
  
  // Parse configuration data
  bool parseCustomerConfig(const String& data, CustomerConfig& config);
  bool parseEngineeringSoftConfig(const String& data, EngineeringSoftConfig& config);
  bool parseEngineeringHardConfig(const String& data, EngineeringHardConfig& config);
  bool parseTemperatureTable(const String& data, TemperatureTable& table);
  
  // Convert config changes to external commands
  ExternalCommand createConfigCommand(ConfigFileType type, const String& raw_data);
  
  // Get parsed configurations
  const CustomerConfig& getCustomerConfig() const { return customer_config_; }
  const EngineeringSoftConfig& getEngineeringSoftConfig() const { return eng_soft_config_; }
  const EngineeringHardConfig& getEngineeringHardConfig() const { return eng_hard_config_; }
  const TemperatureTable& getHeatTable() const { return heat_table_; }
  const TemperatureTable& getCoolTable() const { return cool_table_; }
  
  // File operations
  bool fileExists(const String& path);
  bool deleteConfigFile(ConfigFileType type);
  String readConfigFile(ConfigFileType type);
  bool writeConfigFile(ConfigFileType type, const String& data);
  
  // Statistics
  uint32_t getConfigsLoaded() const { return configs_loaded_; }
  uint32_t getConfigsSaved() const { return configs_saved_; }
  uint32_t getParseErrors() const { return parse_errors_; }
  
  // Error handling
  const String& getLastError() const { return last_error_; }

private:
  // File path helpers
  String getConfigFilePath(ConfigFileType type);
  ConfigFileType getConfigTypeFromPath(const String& path);
  
  // Legacy bridge functions
  void bridgeToLegacyCustomerConfig(const CustomerConfig& config);
  void bridgeToLegacyEngineeringSoftConfig(const EngineeringSoftConfig& config);
  void bridgeToLegacyEngineeringHardConfig(const EngineeringHardConfig& config);
  void bridgeToLegacyHeatTable(const TemperatureTable& table);
  void bridgeToLegacyCoolTable(const TemperatureTable& table);
  
  // Validation
  bool validateCustomerConfig(const CustomerConfig& config);
  bool validateEngineeringSoftConfig(const EngineeringSoftConfig& config);
  bool validateEngineeringHardConfig(const EngineeringHardConfig& config);
  bool validateTemperatureTable(const TemperatureTable& table);
  
  // Parsing helpers
  bool parseConfigLine(const String& line, const String& expected_prefix, 
                      String& remaining_data);
  
  // Configuration storage
  CustomerConfig customer_config_;
  EngineeringSoftConfig eng_soft_config_;
  EngineeringHardConfig eng_hard_config_;
  TemperatureTable heat_table_;
  TemperatureTable cool_table_;
  
  // Statistics
  uint32_t configs_loaded_;
  uint32_t configs_saved_;
  uint32_t parse_errors_;
  
  // Error tracking
  String last_error_;
  
  // SD card availability
  bool sd_available_;
};

// Global adapter instance
extern SdConfigAdapter g_config_adapter;

#endif // SD_CONFIG_ADAPTER_H