#include "io_integration_hooks.h"
#include "../application_core.h"

// External references to legacy variables
extern String inputUART2;
extern bool stringComplete;
extern ApplicationCore g_app;

// UART integration hook
void handleUart2WithAdapter() {
  if (g_app.is_initialized()) {
    g_app.processUartData();
  } else {
    // Fallback to legacy if app not initialized
    handleUart2Legacy();
  }
}

// MQTT integration hook
void mqttCallbackWithAdapter(char* topic, byte* payload, unsigned int length) {
  if (g_app.is_initialized()) {
    g_app.processMqttData(topic, payload, length);
  } else {
    // Fallback to legacy if app not initialized
    mqttCallbackLegacy(topic, payload, length);
  }
}

// Config parsing integration hook
void parseSetWithAdapter(char* Set_array) {
  if (g_app.is_initialized()) {
    g_app.processConfigUpdate("unknown", Set_array);
  } else {
    // Fallback to legacy if app not initialized
    parseSetLegacy(Set_array);
  }
}

// Legacy function implementations (copied from original code when adapters disabled)
void handleUart2Legacy() {
  extern void handleUart2();
  handleUart2();
}

void mqttCallbackLegacy(char* topic, byte* payload, unsigned int length) {
  extern void mqttCallback(char* topic, byte* payload, unsigned int length);
  mqttCallback(topic, payload, length);
}

void parseSetLegacy(char* Set_array) {
  extern void ParseSet(char* Set_array);
  ParseSet(Set_array);
}

// Utility functions
bool isIOAdaptersEnabled() {
#if FF_S2_UNIFIED_DISPATCH || FF_S2_UART_ADAPTER || FF_S2_MQTT_ADAPTER || FF_S2_CONFIG_ADAPTER
  return true;
#else
  return false;
#endif
}

void printIOAdapterStatus() {
  Serial.println("=== IO Adapter Status ===");
  Serial.print("Unified Dispatch: ");
  Serial.println(FF_S2_UNIFIED_DISPATCH ? "ENABLED" : "DISABLED");
  Serial.print("UART Adapter: ");
  Serial.println(FF_S2_UART_ADAPTER ? "ENABLED" : "DISABLED");
  Serial.print("MQTT Adapter: ");
  Serial.println(FF_S2_MQTT_ADAPTER ? "ENABLED" : "DISABLED");
  Serial.print("Config Adapter: ");
  Serial.println(FF_S2_CONFIG_ADAPTER ? "ENABLED" : "DISABLED");
  Serial.print("Trace Compare: ");
  Serial.println(FF_S2_TRACE_COMPARE ? "ENABLED" : "DISABLED");
  Serial.println("========================");
}