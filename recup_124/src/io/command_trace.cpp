#include "command_trace.h"

#if FF_S2_TRACE_COMPARE

// Global tracer instance
CommandTracer g_command_tracer;

CommandTracer::CommandTracer() : current_index_(0), entry_count_(0) {
}

void CommandTracer::init() {
  clearTrace();
  Serial.println("CommandTracer initialized");
}

void CommandTracer::addEntry(const TraceEntry& entry) {
  trace_buffer_[current_index_] = entry;
  current_index_ = (current_index_ + 1) % MAX_TRACE_ENTRIES;
  
  if (entry_count_ < MAX_TRACE_ENTRIES) {
    entry_count_++;
  }
}

void CommandTracer::traceCommand(const ExternalCommand& cmd, const char* event_desc) {
  TraceEntry entry;
  entry.timestamp_ms = millis();
  entry.event_type = TraceEventType::COMMAND_RECEIVED;
  entry.source = cmd.source;
  entry.command_type = cmd.type;
  
  if (event_desc) {
    strncpy(entry.event_description, event_desc, sizeof(entry.event_description) - 1);
    entry.event_description[sizeof(entry.event_description) - 1] = '\0';
  }
  
  addEntry(entry);
}

void CommandTracer::traceLegacyChange(const char* var_name, const char* old_val, 
                                     const char* new_val, const ExternalCommand& cmd) {
  TraceEntry entry;
  entry.timestamp_ms = millis();
  entry.event_type = TraceEventType::LEGACY_CHANGE;
  entry.source = cmd.source;
  entry.command_type = cmd.type;
  
  if (var_name) {
    strncpy(entry.variable_name, var_name, sizeof(entry.variable_name) - 1);
    entry.variable_name[sizeof(entry.variable_name) - 1] = '\0';
  }
  
  if (old_val) {
    strncpy(entry.old_value, old_val, sizeof(entry.old_value) - 1);
    entry.old_value[sizeof(entry.old_value) - 1] = '\0';
  }
  
  if (new_val) {
    strncpy(entry.new_value, new_val, sizeof(entry.new_value) - 1);
    entry.new_value[sizeof(entry.new_value) - 1] = '\0';
  }
  
  snprintf(entry.event_description, sizeof(entry.event_description), 
           "LEGACY_CHANGE: %s %s->%s", var_name ? var_name : "?", 
           old_val ? old_val : "?", new_val ? new_val : "?");
  
  addEntry(entry);
}

void CommandTracer::traceError(const char* error_desc, const ExternalCommand& cmd) {
  TraceEntry entry;
  entry.timestamp_ms = millis();
  entry.event_type = TraceEventType::ERROR_OCCURRED;
  entry.source = cmd.source;
  entry.command_type = cmd.type;
  
  if (error_desc) {
    strncpy(entry.event_description, error_desc, sizeof(entry.event_description) - 1);
    entry.event_description[sizeof(entry.event_description) - 1] = '\0';
  }
  
  addEntry(entry);
}

void CommandTracer::printTrace(int max_entries) {
  Serial.println("=== COMMAND TRACE ===");
  
  if (entry_count_ == 0) {
    Serial.println("No trace entries");
    return;
  }
  
  int entries_to_show = min(max_entries, entry_count_);
  int start_index;
  
  if (entry_count_ < MAX_TRACE_ENTRIES) {
    start_index = max(0, entry_count_ - entries_to_show);
  } else {
    start_index = (current_index_ - entries_to_show + MAX_TRACE_ENTRIES) % MAX_TRACE_ENTRIES;
  }
  
  char buffer[256];
  
  for (int i = 0; i < entries_to_show; i++) {
    int index = (start_index + i) % MAX_TRACE_ENTRIES;
    formatTraceEntry(trace_buffer_[index], buffer, sizeof(buffer));
    Serial.println(buffer);
  }
  
  Serial.println("=== END TRACE ===");
}

void CommandTracer::clearTrace() {
  current_index_ = 0;
  entry_count_ = 0;
}

void CommandTracer::formatTraceEntry(const TraceEntry& entry, char* buffer, size_t buffer_size) {
  const char* event_type_str = "UNKNOWN";
  switch (entry.event_type) {
    case TraceEventType::COMMAND_RECEIVED: event_type_str = "CMD_RCV"; break;
    case TraceEventType::COMMAND_VALIDATED: event_type_str = "CMD_VAL"; break;
    case TraceEventType::COMMAND_DISPATCHED: event_type_str = "CMD_DIS"; break;
    case TraceEventType::LEGACY_CHANGE: event_type_str = "LEG_CHG"; break;
    case TraceEventType::ERROR_OCCURRED: event_type_str = "ERROR"; break;
  }
  
  snprintf(buffer, buffer_size, "[%lu] %s %s/%s: %s", 
           entry.timestamp_ms, event_type_str,
           entry.source == CommandSource::UART_MEGA ? "UART" :
           entry.source == CommandSource::MQTT_HA ? "MQTT" :
           entry.source == CommandSource::SD_CONFIG ? "SD" : "OTHER",
           entry.command_type == CommandType::POWER_ON ? "PWR_ON" :
           entry.command_type == CommandType::POWER_OFF ? "PWR_OFF" :
           entry.command_type == CommandType::SET_TARGET_TEMP ? "SET_TEMP" :
           entry.command_type == CommandType::MODE_HEAT ? "MODE_HEAT" :
           entry.command_type == CommandType::MODE_COOL ? "MODE_COOL" : "OTHER",
           entry.event_description);
}

// Global convenience functions
void traceCommand(const ExternalCommand& cmd, const char* event_desc) {
  g_command_tracer.traceCommand(cmd, event_desc);
}

void traceLegacyChange(const char* var_name, const char* old_val, 
                      const char* new_val, const ExternalCommand& cmd) {
  g_command_tracer.traceLegacyChange(var_name, old_val, new_val, cmd);
}

void traceError(const char* error_desc, const ExternalCommand& cmd) {
  g_command_tracer.traceError(error_desc, cmd);
}

void printBehavioralComparisonReport() {
  Serial.println("\n=== BEHAVIORAL COMPARISON REPORT ===");
  Serial.print("Total trace entries: ");
  Serial.println(g_command_tracer.getTraceCount());
  
  // Print recent trace
  g_command_tracer.printTrace(20);
  
  Serial.println("\n=== RECOMMENDATIONS ===");
  Serial.println("1. Review trace for unexpected legacy changes");
  Serial.println("2. Verify command flow matches expected behavior");
  Serial.println("3. Check for validation failures or errors");
  Serial.println("4. Compare with baseline behavior before enabling unified dispatch");
  Serial.println("=====================================\n");
}

#endif // FF_S2_TRACE_COMPARE