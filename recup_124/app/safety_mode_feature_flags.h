#ifndef SAFETY_MODE_FEATURE_FLAGS_H
#define SAFETY_MODE_FEATURE_FLAGS_H

// Feature flags for Sprint 3 Safety and Mode Management
// Default values maintain legacy behavior (all disabled)

// Enable centralized SafetyManager
// 0 = legacy distributed safety checks (default)
// 1 = route through SafetyManager with shadow mode
#ifndef FF_S3_SAFETY_MANAGER
#define FF_S3_SAFETY_MANAGER 0
#endif

// Enable centralized ModeManager
// 0 = legacy mode handling (default)
// 1 = route through ModeManager with shadow mode
#ifndef FF_S3_MODE_MANAGER
#define FF_S3_MODE_MANAGER 0
#endif

// Enable safety/mode behavioral comparison tracing
// 0 = no tracing
// 1 = trace safety/mode decisions for behavioral equivalence verification
#ifndef FF_S3_TRACE_COMPARE
#define FF_S3_TRACE_COMPARE 0
#endif

#endif // SAFETY_MODE_FEATURE_FLAGS_H