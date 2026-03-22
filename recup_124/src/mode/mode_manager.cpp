#include "mode_manager.h"
#include "../safety/safety_manager.h"

// Global instance
ModeManager g_mode_manager;

ModeManager::ModeManager() 
  : initialized_(false), tracing_enabled_(false), last_stability_check_ms_(0),
    transition_start_ms_(0), safety_manager_(nullptr), history_index_(0) {
  
  // Initialize mode state
  mode_state_ = ModeState();
  
  // Initialize transition history
  for (int i = 0; i < MAX_HISTORY; i++) {
    transition_history_[i] = {HvacSystemMode::UNKNOWN, HvacSystemMode::UNKNOWN, 
                             ModeTransitionReason::SYSTEM_STARTUP, 0, false};
  }
}

void ModeManager::init() {
  reset();
  initialized_ = true;
  
  // Start in OFF mode
  mode_state_.current_mode = HvacSystemMode::OFF;
  mode_state_.requested_mode = HvacSystemMode::OFF;
  mode_state_.mode_start_time_ms = millis();
  mode_state_.last_transition_ms = millis();
  
  if (tracing_enabled_) {
    Serial.println("ModeManager: Initialized in OFF mode");
  }
}

void ModeManager::tick(uint32_t now_ms) {
  if (!initialized_) {
    return;
  }
  
  // Check for transition timeout
  if (mode_state_.transition_in_progress) {
    if (now_ms - transition_start_ms_ > MODE_TRANSITION_TIMEOUT_MS) {
      abortModeTransition("Transition timeout");
    }
  }
  
  // Periodic stability checks
  if (now_ms - last_stability_check_ms_ >= MODE_STABILITY_CHECK_INTERVAL_MS) {
    // Check if current mode is still valid given safety conditions
    if (safety_manager_ && isSafetyBlockingMode(mode_state_.current_mode)) {
      enterFaultMode("Safety blocking current mode");
    }
    
    last_stability_check_ms_ = now_ms;
  }
  
  // Complete pending transitions if conditions are met
  if (mode_state_.transition_in_progress && checkModePrerequisites(mode_state_.requested_mode)) {
    completeModeTransition(true);
  }
}

void ModeManager::reset() {
  mode_state_ = ModeState();
  mode_state_.current_mode = HvacSystemMode::OFF;
  mode_state_.requested_mode = HvacSystemMode::OFF;
  transition_start_ms_ = 0;
  last_stability_check_ms_ = millis();
}

ModeTransitionResult ModeManager::requestModeChange(HvacSystemMode new_mode, ModeTransitionReason reason) {
  if (!initialized_) {
    return ModeTransitionResult::SYSTEM_FAULT;
  }
  
  // Check if already in requested mode
  if (mode_state_.current_mode == new_mode && !mode_state_.transition_in_progress) {
    return ModeTransitionResult::SUCCESS;
  }
  
  // Validate transition
  if (!validateModeTransition(mode_state_.current_mode, new_mode)) {
    if (tracing_enabled_) {
      logModeTransition(mode_state_.current_mode, new_mode, reason, "INVALID_TRANSITION");
    }
    return ModeTransitionResult::INVALID_TRANSITION;
  }
  
  // Check safety permissions
  if (!checkSafetyPermissions(new_mode)) {
    if (tracing_enabled_) {
      logModeTransition(mode_state_.current_mode, new_mode, reason, "BLOCKED_BY_SAFETY");
    }
    return ModeTransitionResult::BLOCKED_BY_SAFETY;
  }
  
  // Check prerequisites
  if (!checkModePrerequisites(new_mode)) {
    if (tracing_enabled_) {
      logModeTransition(mode_state_.current_mode, new_mode, reason, "PRECONDITIONS_NOT_MET");
    }
    return ModeTransitionResult::PRECONDITIONS_NOT_MET;
  }
  
  // Execute transition
  executeModeTransition(new_mode, reason);
  
  if (tracing_enabled_) {
    logModeTransition(mode_state_.current_mode, new_mode, reason, "STARTED");
  }
  
  return ModeTransitionResult::SUCCESS;
}

ModeTransitionResult ModeManager::forceModeChange(HvacSystemMode new_mode, ModeTransitionReason reason) {
  if (!initialized_) {
    return ModeTransitionResult::SYSTEM_FAULT;
  }
  
  // Force mode change bypasses most checks (used for emergency situations)
  executeModeTransition(new_mode, reason);
  
  if (tracing_enabled_) {
    logModeTransition(mode_state_.current_mode, new_mode, reason, "FORCED");
  }
  
  return ModeTransitionResult::SUCCESS;
}

HvacSystemMode ModeManager::getCurrentMode() const {
  return mode_state_.current_mode;
}

HvacSystemMode ModeManager::getRequestedMode() const {
  return mode_state_.requested_mode;
}

bool ModeManager::isTransitionInProgress() const {
  return mode_state_.transition_in_progress;
}

bool ModeManager::isModeStable() const {
  return mode_state_.isStable();
}

uint32_t ModeManager::getTimeInCurrentMode() const {
  return mode_state_.getTimeInCurrentMode();
}

ModeTransitionReason ModeManager::getLastTransitionReason() const {
  return mode_state_.transition_reason;
}

void ModeManager::logModeState() const {
  if (!tracing_enabled_) {
    return;
  }
  
  Serial.print("ModeManager: Current=");
  Serial.print(getModeString(mode_state_.current_mode));
  Serial.print(", Requested=");
  Serial.print(getModeString(mode_state_.requested_mode));
  Serial.print(", InTransition=");
  Serial.print(mode_state_.transition_in_progress ? "YES" : "NO");
  Serial.print(", TimeInMode=");
  Serial.print(getTimeInCurrentMode());
  Serial.println("ms");
}

void ModeManager::enableTracing(bool enable) {
  tracing_enabled_ = enable;
}

void ModeManager::setSafetyManager(SafetyManager* safety_manager) {
  safety_manager_ = safety_manager;
}

bool ModeManager::isSafetyBlockingMode(HvacSystemMode mode) const {
  if (!safety_manager_) {
    return false;
  }
  
  // Check if safety conditions block the requested mode
  if (safety_manager_->hasCriticalFault()) {
    return (mode != HvacSystemMode::OFF && mode != HvacSystemMode::FAULT);
  }
  
  SafetyAction required_action = safety_manager_->getRequiredAction();
  if (required_action == SafetyAction::STOP_IMMEDIATE || required_action == SafetyAction::STOP_GRACEFUL) {
    return (mode != HvacSystemMode::OFF && mode != HvacSystemMode::FAULT);
  }
  
  return false;
}

bool ModeManager::validateModeTransition(HvacSystemMode from, HvacSystemMode to) const {
  return isModeTransitionAllowed(from, to);
}

bool ModeManager::checkModePrerequisites(HvacSystemMode mode) const {
  // Shadow implementation - would check actual system prerequisites
  // For now, always return true to maintain legacy behavior
  
  switch (mode) {
    case HvacSystemMode::OFF:
      return true; // Can always go to OFF
      
    case HvacSystemMode::HEAT:
    case HvacSystemMode::COOL:
      // Would check: sensors available, no critical faults, system ready
      return checkSystemReadiness();
      
    case HvacSystemMode::DEFROST:
      // Would check: defrost conditions met, system in appropriate state
      return checkSystemReadiness();
      
    case HvacSystemMode::FAULT:
      return true; // Can always enter fault mode
      
    default:
      return false;
  }
}

void ModeManager::enterFaultMode(const char* reason) {
  forceModeChange(HvacSystemMode::FAULT, ModeTransitionReason::SAFETY_FAULT);
  
  if (tracing_enabled_) {
    logModeEvent("ENTER_FAULT_MODE", reason);
  }
}

void ModeManager::enterEmergencyStop(const char* reason) {
  forceModeChange(HvacSystemMode::OFF, ModeTransitionReason::SAFETY_FAULT);
  
  if (tracing_enabled_) {
    logModeEvent("EMERGENCY_STOP", reason);
  }
}

bool ModeManager::canExitFaultMode() const {
  if (mode_state_.current_mode != HvacSystemMode::FAULT) {
    return false;
  }
  
  // Can exit fault mode if no critical safety issues remain
  if (safety_manager_) {
    return !safety_manager_->hasCriticalFault();
  }
  
  return true;
}

// Private methods

void ModeManager::executeModeTransition(HvacSystemMode new_mode, ModeTransitionReason reason) {
  HvacSystemMode old_mode = mode_state_.current_mode;
  
  // Start transition
  mode_state_.requested_mode = new_mode;
  mode_state_.transition_reason = reason;
  mode_state_.transition_in_progress = true;
  transition_start_ms_ = millis();
  
  // Exit current mode
  switch (old_mode) {
    case HvacSystemMode::OFF: exitOffMode(); break;
    case HvacSystemMode::HEAT: exitHeatMode(); break;
    case HvacSystemMode::COOL: exitCoolMode(); break;
    case HvacSystemMode::DEFROST: exitDefrostMode(); break;
    case HvacSystemMode::FAULT: exitFaultModeInternal(); break;
    default: break;
  }
  
  // Enter new mode
  switch (new_mode) {
    case HvacSystemMode::OFF: enterOffMode(); break;
    case HvacSystemMode::HEAT: enterHeatMode(); break;
    case HvacSystemMode::COOL: enterCoolMode(); break;
    case HvacSystemMode::DEFROST: enterDefrostMode(); break;
    case HvacSystemMode::FAULT: enterFaultModeInternal(); break;
    default: break;
  }
  
  // Complete transition immediately for simple modes
  if (new_mode == HvacSystemMode::OFF || new_mode == HvacSystemMode::FAULT) {
    completeModeTransition(true);
  }
}

void ModeManager::completeModeTransition(bool successful) {
  if (!mode_state_.transition_in_progress) {
    return;
  }
  
  HvacSystemMode old_mode = mode_state_.current_mode;
  
  if (successful) {
    mode_state_.current_mode = mode_state_.requested_mode;
    mode_state_.mode_start_time_ms = millis();
  }
  
  mode_state_.transition_in_progress = false;
  mode_state_.last_transition_ms = millis();
  
  // Add to history
  addToHistory(old_mode, mode_state_.current_mode, mode_state_.transition_reason, successful);
  
  if (tracing_enabled_) {
    logModeTransition(old_mode, mode_state_.current_mode, mode_state_.transition_reason, 
                     successful ? "COMPLETED" : "FAILED");
  }
}

void ModeManager::abortModeTransition(const char* reason) {
  if (!mode_state_.transition_in_progress) {
    return;
  }
  
  if (tracing_enabled_) {
    logModeEvent("TRANSITION_ABORTED", reason);
  }
  
  mode_state_.requested_mode = mode_state_.current_mode;
  completeModeTransition(false);
}

// Mode entry/exit methods (shadow implementations)

void ModeManager::enterOffMode() {
  // Shadow implementation - would perform actual OFF mode setup
  if (tracing_enabled_) {
    logModeEvent("ENTER_OFF_MODE");
  }
}

void ModeManager::enterHeatMode() {
  // Shadow implementation - would perform actual HEAT mode setup
  if (tracing_enabled_) {
    logModeEvent("ENTER_HEAT_MODE");
  }
}

void ModeManager::enterCoolMode() {
  // Shadow implementation - would perform actual COOL mode setup
  if (tracing_enabled_) {
    logModeEvent("ENTER_COOL_MODE");
  }
}

void ModeManager::enterDefrostMode() {
  // Shadow implementation - would perform actual DEFROST mode setup
  if (tracing_enabled_) {
    logModeEvent("ENTER_DEFROST_MODE");
  }
}

void ModeManager::enterFaultModeInternal() {
  // Shadow implementation - would perform actual FAULT mode setup
  if (tracing_enabled_) {
    logModeEvent("ENTER_FAULT_MODE_INTERNAL");
  }
}

void ModeManager::exitOffMode() {
  // Shadow implementation - would perform actual OFF mode cleanup
  if (tracing_enabled_) {
    logModeEvent("EXIT_OFF_MODE");
  }
}

void ModeManager::exitHeatMode() {
  // Shadow implementation - would perform actual HEAT mode cleanup
  if (tracing_enabled_) {
    logModeEvent("EXIT_HEAT_MODE");
  }
}

void ModeManager::exitCoolMode() {
  // Shadow implementation - would perform actual COOL mode cleanup
  if (tracing_enabled_) {
    logModeEvent("EXIT_COOL_MODE");
  }
}

void ModeManager::exitDefrostMode() {
  // Shadow implementation - would perform actual DEFROST mode cleanup
  if (tracing_enabled_) {
    logModeEvent("EXIT_DEFROST_MODE");
  }
}

void ModeManager::exitFaultModeInternal() {
  // Shadow implementation - would perform actual FAULT mode cleanup
  if (tracing_enabled_) {
    logModeEvent("EXIT_FAULT_MODE_INTERNAL");
  }
}

bool ModeManager::checkSystemReadiness() const {
  // Shadow implementation - would check actual system readiness
  // For now, always return true to maintain legacy behavior
  return true;
}

bool ModeManager::checkSafetyPermissions(HvacSystemMode mode) const {
  return !isSafetyBlockingMode(mode);
}

void ModeManager::addToHistory(HvacSystemMode from, HvacSystemMode to, ModeTransitionReason reason, bool successful) {
  transition_history_[history_index_] = {from, to, reason, millis(), successful};
  history_index_ = (history_index_ + 1) % MAX_HISTORY;
}

void ModeManager::logModeTransition(HvacSystemMode from, HvacSystemMode to, ModeTransitionReason reason, const char* result) const {
  if (!tracing_enabled_) {
    return;
  }
  
  Serial.print("ModeManager: Transition ");
  Serial.print(getModeString(from));
  Serial.print(" -> ");
  Serial.print(getModeString(to));
  Serial.print(" (reason: ");
  Serial.print((int)reason);
  Serial.print(") - ");
  Serial.println(result);
}

void ModeManager::logModeEvent(const char* event, const char* details) const {
  if (!tracing_enabled_) {
    return;
  }
  
  Serial.print("ModeManager: ");
  Serial.print(event);
  if (strlen(details) > 0) {
    Serial.print(" - ");
    Serial.print(details);
  }
  Serial.println();
}