#include "safety_manager.h"

// Global instance
SafetyManager g_safety_manager;

SafetyManager::SafetyManager() 
  : initialized_(false), tracing_enabled_(false), last_check_ms_(0), 
    last_critical_check_ms_(0), active_fault_count_(0), 
    recovery_in_progress_(false), recovery_start_ms_(0), 
    recovery_fault_type_(SafetyFaultType::NONE) {
  
  // Initialize active faults array
  for (int i = 0; i < MAX_ACTIVE_FAULTS; i++) {
    active_faults_[i] = SafetyFault();
  }
}

void SafetyManager::init() {
  reset();
  initialized_ = true;
  
  if (tracing_enabled_) {
    Serial.println("SafetyManager: Initialized");
  }
}

void SafetyManager::tick(uint32_t now_ms) {
  if (!initialized_) {
    return;
  }
  
  // Perform critical checks more frequently
  if (now_ms - last_critical_check_ms_ >= CRITICAL_CHECK_INTERVAL_MS) {
    checkSensorHealth();
    checkCommunicationHealth();
    last_critical_check_ms_ = now_ms;
  }
  
  // Perform regular checks
  if (now_ms - last_check_ms_ >= SAFETY_CHECK_INTERVAL_MS) {
    checkPressureLimits();
    checkTemperatureLimits();
    last_check_ms_ = now_ms;
  }
  
  // Handle recovery timeout
  if (recovery_in_progress_ && (now_ms - recovery_start_ms_ > 30000)) { // 30 second timeout
    if (tracing_enabled_) {
      logRecoveryEvent("RECOVERY_TIMEOUT");
    }
    recovery_in_progress_ = false;
    
    // Re-report the fault if it still exists
    if (recovery_fault_type_ != SafetyFaultType::NONE) {
      reportFault(recovery_fault_type_, "Recovery timeout - fault persists");
    }
  }
}

void SafetyManager::reset() {
  clearAllFaults();
  recovery_in_progress_ = false;
  recovery_start_ms_ = 0;
  recovery_fault_type_ = SafetyFaultType::NONE;
  last_check_ms_ = millis();
  last_critical_check_ms_ = millis();
}

bool SafetyManager::reportFault(SafetyFaultType fault_type, const char* description) {
  if (fault_type == SafetyFaultType::NONE) {
    return false;
  }
  
  // Check if fault already exists
  int existing_index = findFaultIndex(fault_type);
  if (existing_index >= 0) {
    // Update timestamp
    active_faults_[existing_index].timestamp_ms = millis();
    return true;
  }
  
  // Find empty slot
  int empty_slot = findEmptySlot();
  if (empty_slot < 0) {
    if (tracing_enabled_) {
      Serial.println("SafetyManager: No space for new fault - clearing oldest");
    }
    // Remove oldest fault to make space
    empty_slot = 0;
    removeFaultAtIndex(0);
  }
  
  // Create new fault
  SafetyFault new_fault(
    fault_type,
    getSafetyPriority(fault_type),
    getSafetyAction(fault_type),
    description
  );
  
  active_faults_[empty_slot] = new_fault;
  active_fault_count_++;
  
  // Sort by priority
  sortFaultsByPriority();
  
  // Log the event
  if (tracing_enabled_) {
    logFaultEvent(new_fault, "REPORTED");
  }
  
  // Execute safety action
  executeSafetyAction(new_fault.action, fault_type);
  
  return true;
}

bool SafetyManager::clearFault(SafetyFaultType fault_type) {
  int index = findFaultIndex(fault_type);
  if (index < 0) {
    return false;
  }
  
  SafetyFault cleared_fault = active_faults_[index];
  removeFaultAtIndex(index);
  
  if (tracing_enabled_) {
    logFaultEvent(cleared_fault, "CLEARED");
  }
  
  return true;
}

void SafetyManager::clearAllFaults() {
  if (tracing_enabled_ && active_fault_count_ > 0) {
    Serial.println("SafetyManager: Clearing all faults");
  }
  
  for (int i = 0; i < MAX_ACTIVE_FAULTS; i++) {
    active_faults_[i] = SafetyFault();
  }
  active_fault_count_ = 0;
}

bool SafetyManager::hasCriticalFault() const {
  for (int i = 0; i < active_fault_count_; i++) {
    if (active_faults_[i].isCritical()) {
      return true;
    }
  }
  return false;
}

bool SafetyManager::hasActiveFaults() const {
  return active_fault_count_ > 0;
}

SafetyAction SafetyManager::getRequiredAction() const {
  SafetyAction highest_action = SafetyAction::NONE;
  
  for (int i = 0; i < active_fault_count_; i++) {
    if (active_faults_[i].action > highest_action) {
      highest_action = active_faults_[i].action;
    }
  }
  
  return highest_action;
}

SafetyPriority SafetyManager::getHighestPriority() const {
  SafetyPriority highest_priority = SafetyPriority::PRIORITY_LOW;
  
  for (int i = 0; i < active_fault_count_; i++) {
    if (active_faults_[i].priority > highest_priority) {
      highest_priority = active_faults_[i].priority;
    }
  }
  
  return highest_priority;
}

int SafetyManager::getActiveFaultCount() const {
  return active_fault_count_;
}

const SafetyFault* SafetyManager::getActiveFaults() const {
  return active_faults_;
}

const SafetyFault* SafetyManager::getFault(SafetyFaultType fault_type) const {
  int index = findFaultIndex(fault_type);
  return (index >= 0) ? &active_faults_[index] : nullptr;
}

void SafetyManager::checkSensorHealth() {
  // This is a shadow implementation - actual checks would be implemented
  // based on specific sensor validation logic from the existing system
  if (checkSensorValues()) {
    // Sensors are healthy - clear any sensor faults
    clearFault(SafetyFaultType::SENSOR_CRITICAL_FAILURE);
    clearFault(SafetyFaultType::SENSOR_DEGRADED);
    clearFault(SafetyFaultType::SENSOR_NOISE);
  }
}

void SafetyManager::checkPressureLimits() {
  if (checkPressureValues()) {
    clearFault(SafetyFaultType::PRESSURE_CRITICAL_HIGH);
    clearFault(SafetyFaultType::PRESSURE_HIGH_WARNING);
  }
}

void SafetyManager::checkTemperatureLimits() {
  if (checkTemperatureValues()) {
    clearFault(SafetyFaultType::TEMPERATURE_CRITICAL_HIGH);
    clearFault(SafetyFaultType::TEMPERATURE_HIGH_WARNING);
  }
}

void SafetyManager::checkCommunicationHealth() {
  if (checkCommunicationStatus()) {
    clearFault(SafetyFaultType::COMMUNICATION_TIMEOUT);
    clearFault(SafetyFaultType::COMMUNICATION_INTERMITTENT);
  }
}

bool SafetyManager::canAttemptRecovery() const {
  return !recovery_in_progress_ && hasActiveFaults() && !hasCriticalFault();
}

void SafetyManager::attemptRecovery() {
  if (!canAttemptRecovery()) {
    return;
  }
  
  // Find the highest priority fault to attempt recovery
  SafetyFaultType target_fault = SafetyFaultType::NONE;
  for (int i = 0; i < active_fault_count_; i++) {
    if (active_faults_[i].action == SafetyAction::RETRY) {
      target_fault = active_faults_[i].type;
      break;
    }
  }
  
  if (target_fault != SafetyFaultType::NONE) {
    recovery_in_progress_ = true;
    recovery_start_ms_ = millis();
    recovery_fault_type_ = target_fault;
    
    if (tracing_enabled_) {
      logRecoveryEvent("RECOVERY_STARTED");
    }
    
    // Clear the fault temporarily for recovery attempt
    clearFault(target_fault);
  }
}

bool SafetyManager::isRecoveryInProgress() const {
  return recovery_in_progress_;
}

void SafetyManager::enableTracing(bool enable) {
  tracing_enabled_ = enable;
}

void SafetyManager::logSafetyState() const {
  if (!tracing_enabled_) {
    return;
  }
  
  Serial.print("SafetyManager: Active faults: ");
  Serial.print(active_fault_count_);
  Serial.print(", Highest priority: ");
  Serial.print((int)getHighestPriority());
  Serial.print(", Required action: ");
  Serial.println((int)getRequiredAction());
  
  for (int i = 0; i < active_fault_count_; i++) {
    Serial.print("  Fault ");
    Serial.print(i);
    Serial.print(": ");
    Serial.print(getFaultTypeString(active_faults_[i].type));
    Serial.print(" (P:");
    Serial.print((int)active_faults_[i].priority);
    Serial.print(", A:");
    Serial.print((int)active_faults_[i].action);
    Serial.println(")");
  }
}

// Private methods

int SafetyManager::findFaultIndex(SafetyFaultType fault_type) const {
  for (int i = 0; i < active_fault_count_; i++) {
    if (active_faults_[i].type == fault_type) {
      return i;
    }
  }
  return -1;
}

int SafetyManager::findEmptySlot() const {
  if (active_fault_count_ < MAX_ACTIVE_FAULTS) {
    return active_fault_count_;
  }
  return -1;
}

void SafetyManager::removeFaultAtIndex(int index) {
  if (index < 0 || index >= active_fault_count_) {
    return;
  }
  
  // Shift remaining faults down
  for (int i = index; i < active_fault_count_ - 1; i++) {
    active_faults_[i] = active_faults_[i + 1];
  }
  
  // Clear the last slot
  active_faults_[active_fault_count_ - 1] = SafetyFault();
  active_fault_count_--;
}

void SafetyManager::sortFaultsByPriority() {
  // Simple bubble sort by priority (highest first)
  for (int i = 0; i < active_fault_count_ - 1; i++) {
    for (int j = 0; j < active_fault_count_ - i - 1; j++) {
      if (active_faults_[j].priority < active_faults_[j + 1].priority) {
        SafetyFault temp = active_faults_[j];
        active_faults_[j] = active_faults_[j + 1];
        active_faults_[j + 1] = temp;
      }
    }
  }
}

bool SafetyManager::checkSensorValues() {
  // Shadow implementation - would integrate with actual sensor validation
  // For now, always return true (sensors healthy) to maintain legacy behavior
  return true;
}

bool SafetyManager::checkPressureValues() {
  // Shadow implementation - would integrate with actual pressure checks
  // For now, always return true (pressure OK) to maintain legacy behavior
  return true;
}

bool SafetyManager::checkTemperatureValues() {
  // Shadow implementation - would integrate with actual temperature checks
  // For now, always return true (temperature OK) to maintain legacy behavior
  return true;
}

bool SafetyManager::checkCommunicationStatus() {
  // Shadow implementation - would integrate with actual communication checks
  // For now, always return true (communication OK) to maintain legacy behavior
  return true;
}

void SafetyManager::executeSafetyAction(SafetyAction action, SafetyFaultType fault_type) {
  // Shadow implementation - would integrate with actual system control
  // For now, only log the action to maintain legacy behavior
  
  if (tracing_enabled_) {
    Serial.print("SafetyManager: Executing action ");
    Serial.print((int)action);
    Serial.print(" for fault ");
    Serial.println(getFaultTypeString(fault_type));
  }
  
  // In a full implementation, this would:
  // - STOP_IMMEDIATE: Emergency shutdown of compressors, heaters, etc.
  // - STOP_GRACEFUL: Controlled shutdown sequence
  // - DEGRADE: Reduce performance limits
  // - RETRY: Attempt to recover from fault
  // - MONITOR: Log and continue
}

void SafetyManager::logFaultEvent(const SafetyFault& fault, const char* event_type) const {
  if (!tracing_enabled_) {
    return;
  }
  
  Serial.print("SafetyManager: ");
  Serial.print(event_type);
  Serial.print(" - ");
  Serial.print(getFaultTypeString(fault.type));
  Serial.print(" (P:");
  Serial.print((int)fault.priority);
  Serial.print(", A:");
  Serial.print((int)fault.action);
  Serial.print(") - ");
  Serial.println(fault.description);
}

void SafetyManager::logRecoveryEvent(const char* event_type) const {
  if (!tracing_enabled_) {
    return;
  }
  
  Serial.print("SafetyManager: ");
  Serial.print(event_type);
  Serial.print(" - ");
  Serial.println(getFaultTypeString(recovery_fault_type_));
}