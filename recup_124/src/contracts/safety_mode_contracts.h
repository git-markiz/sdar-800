#ifndef SAFETY_MODE_CONTRACTS_H
#define SAFETY_MODE_CONTRACTS_H

#include <Arduino.h>

// =============================================================================
// SAFETY CONTRACTS
// =============================================================================

// Safety fault types with priority levels
enum class SafetyFaultType : uint8_t {
  NONE = 0,
  
  // Critical faults (immediate shutdown)
  SENSOR_CRITICAL_FAILURE = 10,
  PRESSURE_CRITICAL_HIGH = 11,
  TEMPERATURE_CRITICAL_HIGH = 12,
  COMMUNICATION_TIMEOUT = 13,
  
  // Major faults (degraded operation)
  SENSOR_DEGRADED = 20,
  PRESSURE_HIGH_WARNING = 21,
  TEMPERATURE_HIGH_WARNING = 22,
  EEV_CONTROL_FAULT = 23,
  
  // Minor faults (monitoring only)
  SENSOR_NOISE = 30,
  COMMUNICATION_INTERMITTENT = 31,
  PERFORMANCE_DEGRADED = 32
};

// Safety action types
enum class SafetyAction : uint8_t {
  NONE = 0,
  MONITOR,        // Log and continue
  DEGRADE,        // Reduce performance but continue
  RETRY,          // Attempt recovery
  STOP_GRACEFUL,  // Controlled shutdown
  STOP_IMMEDIATE, // Emergency stop
  RESET_REQUIRED  // Full system reset needed
};

// Safety fault priority levels (PRIORITY_* to avoid Arduino LOW/HIGH macros)
enum class SafetyPriority : uint8_t {
  PRIORITY_LOW = 0,
  PRIORITY_MEDIUM = 1,
  PRIORITY_HIGH = 2,
  PRIORITY_CRITICAL = 3
};

// Safety fault descriptor
struct SafetyFault {
  SafetyFaultType type;
  SafetyPriority priority;
  SafetyAction action;
  uint32_t timestamp_ms;
  const char* description;
  
  SafetyFault() : type(SafetyFaultType::NONE), priority(SafetyPriority::PRIORITY_LOW), 
                  action(SafetyAction::NONE), timestamp_ms(0), description("") {}
  
  SafetyFault(SafetyFaultType t, SafetyPriority p, SafetyAction a, const char* desc) 
    : type(t), priority(p), action(a), timestamp_ms(millis()), description(desc) {}
  
  bool isActive() const { return type != SafetyFaultType::NONE; }
  bool isCritical() const { return priority == SafetyPriority::PRIORITY_CRITICAL; }
};

// =============================================================================
// MODE CONTRACTS
// =============================================================================

// HVAC system operation modes (distinct from system_state::SystemMode lifecycle)
enum class HvacSystemMode : uint8_t {
  OFF = 0,
  HEAT = 1,
  COOL = 2,
  DEFROST = 3,
  FAULT = 4,
  UNKNOWN = 255
};

// Mode transition reasons
enum class ModeTransitionReason : uint8_t {
  USER_REQUEST = 0,
  AUTOMATIC_CONTROL = 1,
  SAFETY_FAULT = 2,
  DEFROST_CYCLE = 3,
  RECOVERY = 4,
  SYSTEM_STARTUP = 5
};

// Mode transition result
enum class ModeTransitionResult : uint8_t {
  SUCCESS = 0,
  BLOCKED_BY_SAFETY = 1,
  INVALID_TRANSITION = 2,
  PRECONDITIONS_NOT_MET = 3,
  SYSTEM_FAULT = 4
};

// Mode descriptor
struct ModeState {
  HvacSystemMode current_mode;
  HvacSystemMode requested_mode;
  ModeTransitionReason transition_reason;
  uint32_t mode_start_time_ms;
  uint32_t last_transition_ms;
  bool transition_in_progress;
  
  ModeState() : current_mode(HvacSystemMode::OFF), requested_mode(HvacSystemMode::OFF),
                transition_reason(ModeTransitionReason::SYSTEM_STARTUP),
                mode_start_time_ms(0), last_transition_ms(0), 
                transition_in_progress(false) {}
  
  bool isStable() const { return !transition_in_progress && (current_mode == requested_mode); }
  uint32_t getTimeInCurrentMode() const { return millis() - mode_start_time_ms; }
};

// =============================================================================
// FAULT PRIORITY MATRIX
// =============================================================================

// Get safety priority for fault type
inline SafetyPriority getSafetyPriority(SafetyFaultType fault_type) {
  switch (fault_type) {
    case SafetyFaultType::SENSOR_CRITICAL_FAILURE:
    case SafetyFaultType::PRESSURE_CRITICAL_HIGH:
    case SafetyFaultType::TEMPERATURE_CRITICAL_HIGH:
    case SafetyFaultType::COMMUNICATION_TIMEOUT:
      return SafetyPriority::PRIORITY_CRITICAL;
      
    case SafetyFaultType::SENSOR_DEGRADED:
    case SafetyFaultType::PRESSURE_HIGH_WARNING:
    case SafetyFaultType::TEMPERATURE_HIGH_WARNING:
    case SafetyFaultType::EEV_CONTROL_FAULT:
      return SafetyPriority::PRIORITY_HIGH;
      
    case SafetyFaultType::SENSOR_NOISE:
    case SafetyFaultType::COMMUNICATION_INTERMITTENT:
    case SafetyFaultType::PERFORMANCE_DEGRADED:
      return SafetyPriority::PRIORITY_MEDIUM;
      
    default:
      return SafetyPriority::PRIORITY_LOW;
  }
}

// Get safety action for fault type
inline SafetyAction getSafetyAction(SafetyFaultType fault_type) {
  switch (fault_type) {
    case SafetyFaultType::SENSOR_CRITICAL_FAILURE:
    case SafetyFaultType::PRESSURE_CRITICAL_HIGH:
    case SafetyFaultType::TEMPERATURE_CRITICAL_HIGH:
      return SafetyAction::STOP_IMMEDIATE;
      
    case SafetyFaultType::COMMUNICATION_TIMEOUT:
      return SafetyAction::STOP_GRACEFUL;
      
    case SafetyFaultType::SENSOR_DEGRADED:
    case SafetyFaultType::EEV_CONTROL_FAULT:
      return SafetyAction::DEGRADE;
      
    case SafetyFaultType::PRESSURE_HIGH_WARNING:
    case SafetyFaultType::TEMPERATURE_HIGH_WARNING:
      return SafetyAction::RETRY;
      
    case SafetyFaultType::SENSOR_NOISE:
    case SafetyFaultType::COMMUNICATION_INTERMITTENT:
    case SafetyFaultType::PERFORMANCE_DEGRADED:
      return SafetyAction::MONITOR;
      
    default:
      return SafetyAction::NONE;
  }
}

// =============================================================================
// MODE TRANSITION TABLE
// =============================================================================

// Check if mode transition is allowed
inline bool isModeTransitionAllowed(HvacSystemMode from, HvacSystemMode to) {
  // Always allow transition to FAULT mode
  if (to == HvacSystemMode::FAULT) {
    return true;
  }
  
  // Always allow transition from FAULT to OFF (recovery)
  if (from == HvacSystemMode::FAULT && to == HvacSystemMode::OFF) {
    return true;
  }
  
  // Block transitions from FAULT to operational modes (must go through OFF first)
  if (from == HvacSystemMode::FAULT && (to == HvacSystemMode::HEAT || to == HvacSystemMode::COOL || to == HvacSystemMode::DEFROST)) {
    return false;
  }
  
  // Allow OFF to any operational mode
  if (from == HvacSystemMode::OFF) {
    return (to == HvacSystemMode::HEAT || to == HvacSystemMode::COOL || to == HvacSystemMode::DEFROST);
  }
  
  // Allow operational modes to OFF
  if (to == HvacSystemMode::OFF) {
    return true;
  }
  
  // Allow HEAT <-> COOL transitions
  if ((from == HvacSystemMode::HEAT && to == HvacSystemMode::COOL) || 
      (from == HvacSystemMode::COOL && to == HvacSystemMode::HEAT)) {
    return true;
  }
  
  // Allow operational modes to DEFROST
  if (to == HvacSystemMode::DEFROST && (from == HvacSystemMode::HEAT || from == HvacSystemMode::COOL)) {
    return true;
  }
  
  // Allow DEFROST back to previous operational mode
  if (from == HvacSystemMode::DEFROST && (to == HvacSystemMode::HEAT || to == HvacSystemMode::COOL)) {
    return true;
  }
  
  // Block all other transitions
  return false;
}

// Get mode name as string
inline const char* getModeString(HvacSystemMode mode) {
  switch (mode) {
    case HvacSystemMode::OFF: return "OFF";
    case HvacSystemMode::HEAT: return "HEAT";
    case HvacSystemMode::COOL: return "COOL";
    case HvacSystemMode::DEFROST: return "DEFROST";
    case HvacSystemMode::FAULT: return "FAULT";
    default: return "UNKNOWN";
  }
}

// Get fault type name as string
inline const char* getFaultTypeString(SafetyFaultType fault) {
  switch (fault) {
    case SafetyFaultType::NONE: return "NONE";
    case SafetyFaultType::SENSOR_CRITICAL_FAILURE: return "SENSOR_CRITICAL_FAILURE";
    case SafetyFaultType::PRESSURE_CRITICAL_HIGH: return "PRESSURE_CRITICAL_HIGH";
    case SafetyFaultType::TEMPERATURE_CRITICAL_HIGH: return "TEMPERATURE_CRITICAL_HIGH";
    case SafetyFaultType::COMMUNICATION_TIMEOUT: return "COMMUNICATION_TIMEOUT";
    case SafetyFaultType::SENSOR_DEGRADED: return "SENSOR_DEGRADED";
    case SafetyFaultType::PRESSURE_HIGH_WARNING: return "PRESSURE_HIGH_WARNING";
    case SafetyFaultType::TEMPERATURE_HIGH_WARNING: return "TEMPERATURE_HIGH_WARNING";
    case SafetyFaultType::EEV_CONTROL_FAULT: return "EEV_CONTROL_FAULT";
    case SafetyFaultType::SENSOR_NOISE: return "SENSOR_NOISE";
    case SafetyFaultType::COMMUNICATION_INTERMITTENT: return "COMMUNICATION_INTERMITTENT";
    case SafetyFaultType::PERFORMANCE_DEGRADED: return "PERFORMANCE_DEGRADED";
    default: return "UNKNOWN_FAULT";
  }
}

#endif // SAFETY_MODE_CONTRACTS_H