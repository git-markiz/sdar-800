#ifndef MODE_MANAGER_H
#define MODE_MANAGER_H

#include <Arduino.h>
#include "../contracts/safety_mode_contracts.h"
#include "../safety_mode_feature_flags.h"

// Mode transition timeout (ms)
#define MODE_TRANSITION_TIMEOUT_MS 5000

// Mode stability check interval (ms)
#define MODE_STABILITY_CHECK_INTERVAL_MS 500

class ModeManager {
public:
  ModeManager();
  
  // Initialization and lifecycle
  void init();
  void tick(uint32_t now_ms);
  void reset();
  
  // Mode control
  ModeTransitionResult requestModeChange(SystemMode new_mode, ModeTransitionReason reason);
  ModeTransitionResult forceModeChange(SystemMode new_mode, ModeTransitionReason reason);
  
  // Mode state queries
  SystemMode getCurrentMode() const;
  SystemMode getRequestedMode() const;
  bool isTransitionInProgress() const;
  bool isModeStable() const;
  uint32_t getTimeInCurrentMode() const;
  ModeTransitionReason getLastTransitionReason() const;
  
  // Mode history and logging
  void logModeState() const;
  void enableTracing(bool enable);
  
  // Safety integration
  void setSafetyManager(class SafetyManager* safety_manager);
  bool isSafetyBlockingMode(SystemMode mode) const;
  
  // Mode validation
  bool validateModeTransition(SystemMode from, SystemMode to) const;
  bool checkModePrerequisites(SystemMode mode) const;
  
  // Emergency mode handling
  void enterFaultMode(const char* reason = "");
  void enterEmergencyStop(const char* reason = "");
  bool canExitFaultMode() const;

private:
  // Internal state
  bool initialized_;
  bool tracing_enabled_;
  ModeState mode_state_;
  uint32_t last_stability_check_ms_;
  uint32_t transition_start_ms_;
  
  // Safety integration
  class SafetyManager* safety_manager_;
  
  // Mode transition history (simple ring buffer)
  static const int MAX_HISTORY = 8;
  struct ModeTransition {
    SystemMode from_mode;
    SystemMode to_mode;
    ModeTransitionReason reason;
    uint32_t timestamp_ms;
    bool successful;
  };
  ModeTransition transition_history_[MAX_HISTORY];
  int history_index_;
  
  // Internal methods
  void executeModeTransition(SystemMode new_mode, ModeTransitionReason reason);
  void completeModeTransition(bool successful);
  void abortModeTransition(const char* reason);
  
  // Mode-specific operations
  void enterOffMode();
  void enterHeatMode();
  void enterCoolMode();
  void enterDefrostMode();
  void enterFaultModeInternal();
  
  void exitOffMode();
  void exitHeatMode();
  void exitCoolMode();
  void exitDefrostMode();
  void exitFaultModeInternal();
  
  // Validation helpers
  bool checkSystemReadiness() const;
  bool checkSafetyPermissions(SystemMode mode) const;
  
  // History management
  void addToHistory(SystemMode from, SystemMode to, ModeTransitionReason reason, bool successful);
  
  // Logging helpers
  void logModeTransition(SystemMode from, SystemMode to, ModeTransitionReason reason, const char* result) const;
  void logModeEvent(const char* event, const char* details = "") const;
};

// Global instance
extern ModeManager g_mode_manager;

#endif // MODE_MANAGER_H