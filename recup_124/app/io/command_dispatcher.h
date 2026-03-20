#ifndef COMMAND_DISPATCHER_H
#define COMMAND_DISPATCHER_H

#include <Arduino.h>
#include "external_command.h"
#include "io_feature_flags.h"

// Forward declarations for legacy handlers
extern bool SET_ON;
extern int T_goal;
extern int modeHP;
extern int fan_pr, fan_v;
extern bool manual_damper_control, manual_damper_state;

// Legacy function declarations
extern void Ottaika_START();
extern void Ottaika_STOP();
extern void ParseSet(char* Set_array);
extern void sendDamperStatus();

// Command handler function pointer type
typedef bool (*CommandHandler)(const ExternalCommand& cmd);

// Command dispatcher class
class CommandDispatcher {
public:
  CommandDispatcher();
  
  // Initialize dispatcher
  void init();
  
  // Process external command
  bool dispatch(const ExternalCommand& cmd);
  
  // Process control intent (higher level)
  bool dispatchIntent(const ControlIntentData& intent);
  
  // Register custom handler for specific command type
  void registerHandler(CommandType type, CommandHandler handler);
  
  // Statistics
  uint32_t getProcessedCount() const { return processed_count_; }
  uint32_t getFailedCount() const { return failed_count_; }
  uint32_t getValidationFailures() const { return validation_failures_; }
  
  // Reset statistics
  void resetStats();

private:
  // Internal handlers for different command categories
  bool handleSystemCommand(const ExternalCommand& cmd);
  bool handleThermalCommand(const ExternalCommand& cmd);
  bool handleAirflowCommand(const ExternalCommand& cmd);
  bool handleEquipmentCommand(const ExternalCommand& cmd);
  bool handleConfigCommand(const ExternalCommand& cmd);
  bool handleSensorCommand(const ExternalCommand& cmd);
  
  // Legacy bridge functions - route to existing handlers
  bool bridgeToLegacyPowerControl(const ExternalCommand& cmd);
  bool bridgeToLegacyModeControl(const ExternalCommand& cmd);
  bool bridgeToLegacyTempControl(const ExternalCommand& cmd);
  bool bridgeToLegacyFanControl(const ExternalCommand& cmd);
  bool bridgeToLegacyDefrostControl(const ExternalCommand& cmd);
  bool bridgeToLegacyDamperControl(const ExternalCommand& cmd);
  bool bridgeToLegacyConfigParsing(const ExternalCommand& cmd);
  
  // Validation
  bool validateCommand(const ExternalCommand& cmd);
  bool validateSystemState(const ExternalCommand& cmd);
  
  // Statistics
  uint32_t processed_count_;
  uint32_t failed_count_;
  uint32_t validation_failures_;
  
  // Custom handlers registry (simple array for now)
  struct HandlerEntry {
    CommandType type;
    CommandHandler handler;
  };
  static const int MAX_CUSTOM_HANDLERS = 16;
  HandlerEntry custom_handlers_[MAX_CUSTOM_HANDLERS];
  int custom_handler_count_;
  
  // Find custom handler
  CommandHandler findCustomHandler(CommandType type);
};

// Global dispatcher instance
extern CommandDispatcher g_command_dispatcher;

// Convenience functions for different sources
bool dispatchUartCommand(const ExternalCommand& cmd);
bool dispatchMqttCommand(const ExternalCommand& cmd);
bool dispatchConfigCommand(const ExternalCommand& cmd);

#endif // COMMAND_DISPATCHER_H