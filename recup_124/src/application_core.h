#ifndef APPLICATION_CORE_H
#define APPLICATION_CORE_H

#include <Arduino.h>
#include "system_state.h"
#include "task_scheduler.h"
#include "io/io_feature_flags.h"
#include "safety_mode_feature_flags.h"
#include "domain/domain_feature_flags.h"

// Forward declarations for IO adapters
#if FF_S2_UNIFIED_DISPATCH || FF_S2_TRACE_COMPARE
#include "io/command_dispatcher.h"
#include "io/command_trace.h"
#include "io/uart_mega_adapter.h"
#include "io/mqtt_adapter.h"
#include "io/sd_config_adapter.h"
#endif

// Types used by public API (always needed regardless of FF_S3)
#include "contracts/safety_mode_contracts.h"

// Forward declarations for Safety and Mode managers
#if FF_S3_SAFETY_MANAGER || FF_S3_MODE_MANAGER || FF_S3_TRACE_COMPARE
class SafetyManager;
class ModeManager;
#endif

class ApplicationCore {
 public:
  ApplicationCore();
  void init();
  void tick(uint32_t now_ms);
  bool is_initialized() const;
  
  // IO processing methods
  void processUartData();
  void processMqttData(char* topic, byte* payload, unsigned int length);
  void processConfigUpdate(const char* config_type, const char* config_data);
  
  // Safety and Mode management methods (Sprint 3)
  void processSafetyChecks();
  void processModeManagement();
  void reportSafetyFault(SafetyFaultType fault_type, const char* description = "");
  ModeTransitionResult requestModeChange(HvacSystemMode new_mode, ModeTransitionReason reason);
  
  // Safety and Mode state queries
  bool hasCriticalSafetyFault() const;
  HvacSystemMode getCurrentSystemMode() const;
  bool isModeTransitionInProgress() const;

 private:
  bool initialized_;
  SystemState state_;
  TaskScheduler scheduler_;
  
  // IO initialization
  void initIOAdapters();
  
  // Safety and Mode initialization (Sprint 3)
  void initSafetyModeManagers();

#if FF_S4_DOMAIN_LAYER
  // Sprint 4 — доменные фасады (Defrost/EEV/…); по умолчанию флаг выключен.
  void initDomainLayer();
#endif
};

extern ApplicationCore g_app;

#endif