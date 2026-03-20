#ifndef COMMAND_TRACE_H
#define COMMAND_TRACE_H

#include <Arduino.h>
#include "external_command.h"
#include "io_feature_flags.h"

#if FF_S2_TRACE_COMPARE

// Trace event types
enum class TraceEventType {
  COMMAND_RECEIVED,
  COMMAND_VALIDATED,
  COMMAND_DISPATCHED,
  LEGACY_CHANGE,
  ERROR_OCCURRED
};

// Trace entry structure
struct TraceEntry {
  uint32_t timestamp_ms;
  TraceEventType event_type;
  CommandSource source;
  CommandType command_type;
  char event_description[64];
  char old_value[32];
  char new_value[32];
  char variable_name[32];
  
  TraceEntry() : timestamp_ms(0), event_type(TraceEventType::COMMAND_RECEIVED),
                source(CommandSource::INTERNAL), command_type(CommandType::UNKNOWN) {
    event_description[0] = '\0';
    old_value[0] = '\0';
    new_value[0] = '\0';
    variable_name[0] = '\0';
  }
};

// Circular buffer for trace entries
class CommandTracer {
public:
  static const int MAX_TRACE_ENTRIES = 100;
  
  CommandTracer();
  
  // Initialize tracer
  void init();
  
  // Add trace entry
  void addEntry(const TraceEntry& entry);
  
  // Convenience functions for common trace events
  void traceCommand(const ExternalCommand& cmd, const char* event_desc);
  void traceLegacyChange(const char* var_name, const char* old_val, 
                        const char* new_val, const ExternalCommand& cmd);
  void traceError(const char* error_desc, const ExternalCommand& cmd);
  
  // Print trace buffer to serial
  void printTrace(int max_entries = 20);
  
  // Clear trace buffer
  void clearTrace();
  
  // Get trace statistics
  int getTraceCount() const { return entry_count_; }
  int getBufferSize() const { return MAX_TRACE_ENTRIES; }
  
  // Check if buffer is full
  bool isBufferFull() const { return entry_count_ >= MAX_TRACE_ENTRIES; }

private:
  TraceEntry trace_buffer_[MAX_TRACE_ENTRIES];
  int current_index_;
  int entry_count_;
  
  // Helper to format trace entry for output
  void formatTraceEntry(const TraceEntry& entry, char* buffer, size_t buffer_size);
};

// Global tracer instance
extern CommandTracer g_command_tracer;

// Convenience functions
void traceCommand(const ExternalCommand& cmd, const char* event_desc);
void traceLegacyChange(const char* var_name, const char* old_val, 
                      const char* new_val, const ExternalCommand& cmd);
void traceError(const char* error_desc, const ExternalCommand& cmd);

// Print comparison report
void printBehavioralComparisonReport();

#else

// Empty implementations when tracing is disabled
inline void traceCommand(const ExternalCommand& cmd, const char* event_desc) {}
inline void traceLegacyChange(const char* var_name, const char* old_val, 
                             const char* new_val, const ExternalCommand& cmd) {}
inline void traceError(const char* error_desc, const ExternalCommand& cmd) {}
inline void printBehavioralComparisonReport() {}

#endif // FF_S2_TRACE_COMPARE

#endif // COMMAND_TRACE_H