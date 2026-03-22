#include "application_core.h"

// Include full definitions for Safety and Mode managers when enabled
#if FF_S3_SAFETY_MANAGER || FF_S3_MODE_MANAGER || FF_S3_TRACE_COMPARE
#include "safety/safety_manager.h"
#include "mode/mode_manager.h"
#endif

#if FF_S4_DOMAIN_LAYER
#include "domain/domain_registry.h"
#endif

ApplicationCore g_app;
SystemState g_system_state;

ApplicationCore::ApplicationCore() : initialized_(false) {}

void ApplicationCore::init() {
  state_.reset();
  scheduler_.reset();

  // Initialize IO adapters if enabled
  initIOAdapters();

  // Initialize Safety and Mode managers if enabled (Sprint 3)
  initSafetyModeManagers();

#if FF_S4_DOMAIN_LAYER
  initDomainLayer();
#endif

  initialized_ = true;
  Serial.println("[g_app] init OK");
}

void ApplicationCore::tick(uint32_t now_ms) {
  if (!initialized_) {
    return;
  }

  scheduler_.tick(now_ms);

  // Process Safety and Mode management if enabled (Sprint 3)
  processSafetyChecks();
  processModeManagement();

  // Minimal runtime trace for Gates B/C evidence (once per 60s)
  static uint32_t last_trace_ms = 0;
  if (now_ms - last_trace_ms >= 60000) {
    Serial.print("[g_app] tick ");
    Serial.println(now_ms);
    last_trace_ms = now_ms;
  }
}

bool ApplicationCore::is_initialized() const {
  return initialized_;
}

void ApplicationCore::initIOAdapters() {
#if FF_S2_UNIFIED_DISPATCH || FF_S2_TRACE_COMPARE
  // Initialize command dispatcher
  g_command_dispatcher.init();
  
  #if FF_S2_TRACE_COMPARE
  // Initialize command tracer
  g_command_tracer.init();
  #endif
  
  // Initialize IO adapters
  g_uart_adapter.init();
  g_mqtt_adapter.init();
  g_config_adapter.init();
  
  Serial.println("IO Adapters initialized (Sprint 2)");
#else
  Serial.println("IO Adapters disabled - using legacy paths");
#endif
}

void ApplicationCore::processUartData() {
#if FF_S2_UART_ADAPTER
  // Process through new UART adapter
  g_uart_adapter.processIncoming();
#else
  // Use legacy UART processing
  extern void handleUart2Legacy();
  handleUart2Legacy();
#endif
}

void ApplicationCore::processMqttData(char* topic, byte* payload, unsigned int length) {
#if FF_S2_MQTT_ADAPTER
  // Process through new MQTT adapter
  g_mqtt_adapter.processCallback(topic, payload, length);
#else
  // Use legacy MQTT callback
  extern void mqttCallbackLegacy(char* topic, byte* payload, unsigned int length);
  mqttCallbackLegacy(topic, payload, length);
#endif
}

void ApplicationCore::processConfigUpdate(const char* config_type, const char* config_data) {
#if FF_S2_CONFIG_ADAPTER
  ConfigFileType type = ConfigFileType::UNKNOWN;
  if (strcmp(config_type, "custom") == 0) {
    type = ConfigFileType::CUSTOM;
  } else if (strcmp(config_type, "eng_soft") == 0) {
    type = ConfigFileType::ENG_SOFT;
  } else if (strcmp(config_type, "eng_hard") == 0) {
    type = ConfigFileType::ENG_HARD;
  } else if (strcmp(config_type, "heat_table") == 0) {
    type = ConfigFileType::HEAT_TABLE;
  } else if (strcmp(config_type, "cool_table") == 0) {
    type = ConfigFileType::COOL_TABLE;
  }

  if (type != ConfigFileType::UNKNOWN) {
    g_config_adapter.saveConfig(type, String(config_data));
  } else {
    extern void parseSetLegacy(char* Set_array);
    parseSetLegacy(const_cast<char*>(config_data));
  }
#else
  // Use legacy config parsing
  extern void parseSetLegacy(char* Set_array);
  parseSetLegacy(const_cast<char*>(config_data));
#endif
}

// =============================================================================
// SPRINT 3: SAFETY AND MODE MANAGEMENT INTEGRATION
// =============================================================================

void ApplicationCore::initSafetyModeManagers() {
#if FF_S3_SAFETY_MANAGER || FF_S3_MODE_MANAGER || FF_S3_TRACE_COMPARE
  
  #if FF_S3_SAFETY_MANAGER
  // Initialize SafetyManager
  g_safety_manager.init();
  
    #if FF_S3_TRACE_COMPARE
    g_safety_manager.enableTracing(true);
    #endif
  
  Serial.println("SafetyManager initialized (Sprint 3)");
  #endif
  
  #if FF_S3_MODE_MANAGER
  // Initialize ModeManager
  g_mode_manager.init();
  
    #if FF_S3_SAFETY_MANAGER
    // Link SafetyManager to ModeManager for safety-based mode blocking
    g_mode_manager.setSafetyManager(&g_safety_manager);
    #endif
  
    #if FF_S3_TRACE_COMPARE
    g_mode_manager.enableTracing(true);
    #endif
  
  Serial.println("ModeManager initialized (Sprint 3)");
  #endif
  
  Serial.println("Safety and Mode managers initialized (Sprint 3)");
#else
  Serial.println("Safety and Mode managers disabled - using legacy behavior");
#endif
}

void ApplicationCore::processSafetyChecks() {
#if FF_S3_SAFETY_MANAGER
  // Process SafetyManager tick in shadow mode
  g_safety_manager.tick(millis());
  
  #if FF_S3_TRACE_COMPARE
  // In trace mode, log safety state periodically for comparison
  static uint32_t last_safety_log = 0;
  if (millis() - last_safety_log > 10000) { // Every 10 seconds
    g_safety_manager.logSafetyState();
    last_safety_log = millis();
  }
  #endif
#else
  // Legacy safety checks would be called here
  // For now, this is a no-op to maintain existing behavior
#endif
}

void ApplicationCore::processModeManagement() {
#if FF_S3_MODE_MANAGER
  // Process ModeManager tick in shadow mode
  g_mode_manager.tick(millis());
  
  #if FF_S3_TRACE_COMPARE
  // In trace mode, log mode state periodically for comparison
  static uint32_t last_mode_log = 0;
  if (millis() - last_mode_log > 5000) { // Every 5 seconds
    g_mode_manager.logModeState();
    last_mode_log = millis();
  }
  #endif
#else
  // Legacy mode management would be called here
  // For now, this is a no-op to maintain existing behavior
#endif
}

void ApplicationCore::reportSafetyFault(SafetyFaultType fault_type, const char* description) {
#if FF_S3_SAFETY_MANAGER
  // Report fault through SafetyManager
  g_safety_manager.reportFault(fault_type, description);
  
  #if FF_S3_TRACE_COMPARE
  Serial.print("ApplicationCore: Safety fault reported via SafetyManager - ");
  Serial.println(getFaultTypeString(fault_type));
  #endif
#else
  // Legacy fault handling would be called here
  #if FF_S3_TRACE_COMPARE
  Serial.print("ApplicationCore: Safety fault reported via legacy path - ");
  Serial.println(getFaultTypeString(fault_type));
  #endif
#endif
}

ModeTransitionResult ApplicationCore::requestModeChange(HvacSystemMode new_mode, ModeTransitionReason reason) {
#if FF_S3_MODE_MANAGER
  // Request mode change through ModeManager
  ModeTransitionResult result = g_mode_manager.requestModeChange(new_mode, reason);
  
  #if FF_S3_TRACE_COMPARE
  Serial.print("ApplicationCore: Mode change requested via ModeManager - ");
  Serial.print(getModeString(new_mode));
  Serial.print(" (result: ");
  Serial.print((int)result);
  Serial.println(")");
  #endif
  
  return result;
#else
  // Legacy mode change would be called here
  #if FF_S3_TRACE_COMPARE
  Serial.print("ApplicationCore: Mode change requested via legacy path - ");
  Serial.println(getModeString(new_mode));
  #endif
  
  // Return success for legacy compatibility
  return ModeTransitionResult::SUCCESS;
#endif
}

bool ApplicationCore::hasCriticalSafetyFault() const {
#if FF_S3_SAFETY_MANAGER
  return g_safety_manager.hasCriticalFault();
#else
  // Legacy critical fault check would be called here
  // For now, return false to maintain existing behavior
  return false;
#endif
}

HvacSystemMode ApplicationCore::getCurrentSystemMode() const {
#if FF_S3_MODE_MANAGER
  return g_mode_manager.getCurrentMode();
#else
  // Legacy mode query would be called here
  // For now, return OFF to maintain existing behavior
  return HvacSystemMode::OFF;
#endif
}

bool ApplicationCore::isModeTransitionInProgress() const {
#if FF_S3_MODE_MANAGER
  return g_mode_manager.isTransitionInProgress();
#else
  // Legacy transition check would be called here
  // For now, return false to maintain existing behavior
  return false;
#endif
}

#if FF_S4_DOMAIN_LAYER
void ApplicationCore::initDomainLayer() {
  domain_registry_init();
}
#endif