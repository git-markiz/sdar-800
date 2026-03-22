#ifndef IO_FEATURE_FLAGS_H
#define IO_FEATURE_FLAGS_H

// Feature flags for Sprint 2 IO layer
// Default values maintain legacy behavior

// Enable unified command dispatch through new IO adapters
// 0 = legacy direct path (default)
// 1 = route through new command dispatcher
#ifndef FF_S2_UNIFIED_DISPATCH
#define FF_S2_UNIFIED_DISPATCH 0
#endif

// Enable command tracing for comparison with legacy behavior
// 0 = no tracing
// 1 = trace commands for behavioral equivalence verification (default)
#ifndef FF_S2_TRACE_COMPARE
#define FF_S2_TRACE_COMPARE 0
#endif

// Enable UART adapter layer
// 0 = legacy UART parsing
// 1 = use UartMegaAdapter
#ifndef FF_S2_UART_ADAPTER
#define FF_S2_UART_ADAPTER 0
#endif

// Enable MQTT adapter layer
// 0 = legacy MQTT callback direct writes
// 1 = use MqttAdapter with command dispatch
#ifndef FF_S2_MQTT_ADAPTER
#define FF_S2_MQTT_ADAPTER 0
#endif

// Enable SD config adapter layer
// 0 = legacy config parsing
// 1 = use SdConfigAdapter
#ifndef FF_S2_CONFIG_ADAPTER
#define FF_S2_CONFIG_ADAPTER 0
#endif

#endif // IO_FEATURE_FLAGS_H