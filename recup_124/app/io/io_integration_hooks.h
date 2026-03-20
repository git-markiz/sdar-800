#ifndef IO_INTEGRATION_HOOKS_H
#define IO_INTEGRATION_HOOKS_H

#include <Arduino.h>
#include "io_feature_flags.h"

// Integration hooks for existing code points
// These provide safe integration points without breaking existing functionality

// UART integration hook
void handleUart2WithAdapter();

// MQTT integration hook  
void mqttCallbackWithAdapter(char* topic, byte* payload, unsigned int length);

// Config parsing integration hook
void parseSetWithAdapter(char* Set_array);

// Legacy function wrappers (when adapters are disabled)
void handleUart2Legacy();
void mqttCallbackLegacy(char* topic, byte* payload, unsigned int length);
void parseSetLegacy(char* Set_array);

// Utility functions for safe integration
bool isIOAdaptersEnabled();
void printIOAdapterStatus();

#endif // IO_INTEGRATION_HOOKS_H