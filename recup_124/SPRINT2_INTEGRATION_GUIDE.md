# Sprint 2 Integration Guide

## Overview
This document provides safe integration points for Sprint 2 IO adapters without breaking existing functionality.

## Integration Points

### 1. UART Processing (var.ino)

**Current function:** `handleUart2()`
**Location:** Line ~140 in var.ino

**Safe Integration:**
```cpp
// Add at the top of var.ino
#include "app/io/io_integration_hooks.h"

// Replace the call to handleUart2() with:
handleUart2WithAdapter();
```

**Alternative (Minimal Risk):**
Add this at the beginning of existing `handleUart2()` function:
```cpp
void handleUart2() {
  // TODO: Sprint 2 - Add UART adapter integration here
  #if FF_S2_UART_ADAPTER
  if (g_app.is_initialized()) {
    g_app.processUartData();
    return; // Skip legacy processing
  }
  #endif
  
  // Original legacy code continues below...
  while (Serial2.available()) {
    // ... existing code ...
  }
}
```

### 2. MQTT Callback (ha_integration.ino)

**Current function:** `mqttCallback(char* topic, byte* payload, unsigned int length)`
**Location:** Line ~76 in ha_integration.ino

**Safe Integration:**
```cpp
// Add at the top of ha_integration.ino
#include "app/io/io_integration_hooks.h"

// Replace mqttCallback with:
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  mqttCallbackWithAdapter(topic, payload, length);
}
```

**Alternative (Minimal Risk):**
Add this at the beginning of existing `mqttCallback()` function:
```cpp
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  // TODO: Sprint 2 - Add MQTT adapter integration here
  #if FF_S2_MQTT_ADAPTER
  if (g_app.is_initialized()) {
    g_app.processMqttData(topic, payload, length);
    return; // Skip legacy processing
  }
  #endif
  
  // Original legacy code continues below...
  String message;
  for (int i = 0; i < length; i++) {
    // ... existing code ...
  }
}
```

### 3. Config Parsing (communication.ino)

**Current function:** `ParseSet(char *Set_array)`
**Location:** Line ~50 in communication.ino

**Safe Integration:**
```cpp
// Add at the top of communication.ino
#include "app/io/io_integration_hooks.h"

// Replace ParseSet with:
void ParseSet(char *Set_array) {
  parseSetWithAdapter(Set_array);
}
```

**Alternative (Minimal Risk):**
Add this at the beginning of existing `ParseSet()` function:
```cpp
void ParseSet(char *Set_array) {
  // TODO: Sprint 2 - Add config adapter integration here
  #if FF_S2_CONFIG_ADAPTER
  if (g_app.is_initialized()) {
    g_app.processConfigUpdate("unknown", Set_array);
    return; // Skip legacy processing
  }
  #endif
  
  // Original legacy code continues below...
  GParser data(Set_array, ';');
  // ... existing code ...
}
```

### 4. Application Core Integration (recup_124.ino)

**Location:** In `setup()` and `loop()` functions

**Safe Integration in setup():**
```cpp
void setup() {
  // ... existing setup code ...
  
  // Initialize application core (Sprint 1)
  g_app.init();
  
  // Print IO adapter status (Sprint 2)
  #include "app/io/io_integration_hooks.h"
  printIOAdapterStatus();
  
  // ... rest of setup ...
}
```

**Safe Integration in loop():**
```cpp
void loop() {
  uint32_t now_ms = millis();
  
  // Application core tick (Sprint 1)
  g_app.tick(now_ms);
  
  // ... existing loop code ...
}
```

## Feature Flag Configuration

All new functionality is controlled by feature flags in `app/io/io_feature_flags.h`:

```cpp
// Default values (safe - no behavior change)
#define FF_S2_UNIFIED_DISPATCH 0    // Disable unified dispatch
#define FF_S2_TRACE_COMPARE 1       // Enable tracing for comparison
#define FF_S2_UART_ADAPTER 0        // Disable UART adapter
#define FF_S2_MQTT_ADAPTER 0        // Disable MQTT adapter  
#define FF_S2_CONFIG_ADAPTER 0      // Disable config adapter
```

## Testing Procedure

1. **Baseline Test:** Compile and run with all flags disabled (default)
2. **Trace Test:** Enable FF_S2_TRACE_COMPARE=1, verify tracing works
3. **Individual Adapters:** Enable one adapter at a time and test
4. **Full Integration:** Enable all adapters and test complete functionality

## Rollback Plan

If any issues occur:
1. Set all feature flags to 0 in `io_feature_flags.h`
2. Recompile - system will use original legacy paths
3. Remove any integration hook calls if needed

## Behavioral Equivalence Verification

Use the command tracer to verify equivalent behavior:
```cpp
// In setup() or loop()
#if FF_S2_TRACE_COMPARE
printBehavioralComparisonReport();
#endif
```

## Files Modified

### New Files Created:
- `app/io/io_feature_flags.h` - Feature flag configuration
- `app/io/external_command.h/.cpp` - Unified command model
- `app/io/command_dispatcher.h/.cpp` - Command routing
- `app/io/uart_mega_adapter.h/.cpp` - UART protocol handling
- `app/io/mqtt_adapter.h/.cpp` - MQTT command processing
- `app/io/sd_config_adapter.h/.cpp` - Configuration file handling
- `app/io/command_trace.h/.cpp` - Command tracing for verification
- `app/io/io_integration_hooks.h/.cpp` - Safe integration points

### Files to Modify (Optional):
- `recup_124.ino` - Add app core initialization and status printing
- `var.ino` - Replace handleUart2() call with handleUart2WithAdapter()
- `ha_integration.ino` - Replace mqttCallback with mqttCallbackWithAdapter()
- `communication.ino` - Replace ParseSet with parseSetWithAdapter()

## Compilation Requirements

Add these includes where needed:
```cpp
#include "app/application_core.h"
#include "app/io/io_integration_hooks.h"
```

## Success Criteria

1. ✅ System compiles without errors with default flags
2. ✅ System runs with identical behavior when adapters disabled
3. ✅ Command tracing works when enabled
4. ✅ Individual adapters can be enabled without breaking functionality
5. ✅ Full adapter integration maintains behavioral equivalence
6. ✅ Easy rollback to legacy behavior by changing flags

## Next Steps (Sprint 3)

After Sprint 2 is stable:
1. Enable adapters by default
2. Remove legacy code paths
3. Add safety manager integration
4. Implement mode manager