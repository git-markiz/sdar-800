#ifndef SAFETY_MANAGER_H
#define SAFETY_MANAGER_H

#include <Arduino.h>
#include "../contracts/safety_mode_contracts.h"
#include "../safety_mode_feature_flags.h"

// Maximum number of active faults to track
#define MAX_ACTIVE_FAULTS 8

// Safety check intervals (ms)
#define SAFETY_CHECK_INTERVAL_MS 1000
#define CRITICAL_CHECK_INTERVAL_MS 100

class SafetyManager {
public:
  SafetyManager();
  
  // Initialization and lifecycle
  void init();
  void tick(uint32_t now_ms);
  void reset();
  
  // Fault management
  bool reportFault(SafetyFaultType fault_type, const char* description = "");
  bool clearFault(SafetyFaultType fault_type);
  void clearAllFaults();
  
  // Safety state queries
  bool hasCriticalFault() const;
  bool hasActiveFaults() const;
  SafetyAction getRequiredAction() const;
  SafetyPriority getHighestPriority() const;
  
  // Fault information
  int getActiveFaultCount() const;
  const SafetyFault* getActiveFaults() const;
  const SafetyFault* getFault(SafetyFaultType fault_type) const;
  
  // Safety checks (to be called by system)
  void checkSensorHealth();
  void checkPressureLimits();
  void checkTemperatureLimits();
  void checkCommunicationHealth();
  
  // Recovery management
  bool canAttemptRecovery() const;
  void attemptRecovery();
  bool isRecoveryInProgress() const;
  
  // Trace and logging
  void enableTracing(bool enable);
  void logSafetyState() const;

private:
  // Internal state
  bool initialized_;
  bool tracing_enabled_;
  uint32_t last_check_ms_;
  uint32_t last_critical_check_ms_;
  
  // Active faults storage
  SafetyFault active_faults_[MAX_ACTIVE_FAULTS];
  int active_fault_count_;
  
  // Recovery state
  bool recovery_in_progress_;
  uint32_t recovery_start_ms_;
  SafetyFaultType recovery_fault_type_;
  
  // Internal methods
  int findFaultIndex(SafetyFaultType fault_type) const;
  int findEmptySlot() const;
  void removeFaultAtIndex(int index);
  void sortFaultsByPriority();
  
  // Safety check implementations
  bool checkSensorValues();
  bool checkPressureValues();
  bool checkTemperatureValues();
  bool checkCommunicationStatus();
  
  // Action execution
  void executeSafetyAction(SafetyAction action, SafetyFaultType fault_type);
  
  // Logging helpers
  void logFaultEvent(const SafetyFault& fault, const char* event_type) const;
  void logRecoveryEvent(const char* event_type) const;
};

// Global instance
extern SafetyManager g_safety_manager;

#endif // SAFETY_MANAGER_H