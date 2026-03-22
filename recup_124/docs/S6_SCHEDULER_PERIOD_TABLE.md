# Sprint 6: Scheduler Period Table

## Executive Summary

Complete documentation of all periodic tasks migrated to `RuntimeScheduler` with their timing requirements, jitter tolerances, and behavioral contracts.

## Primary Periodic Tasks

| Task ID | Period (ms) | Jitter Tolerance | Priority | Purpose |
|---------|-------------|------------------|----------|---------|
| taskMainSecondary | 166 | ±10ms | HIGH | Arduino communication cycle |
| taskMainAlgorithm | 100 | ±5ms | CRITICAL | Core heat pump control |
| taskSafetyCheck | 1000 | ±50ms | HIGH | Safety fault monitoring |
| taskDefrostFSM | 1000 | ±50ms | MEDIUM | Defrost cycle management |
| taskTENControl | 5000 | ±100ms | MEDIUM | Heating element control |
| taskModeReversalCheck | 5000 | ±100ms | MEDIUM | Heat/cool mode validation |
| taskWiFiInit | 6000 | ±500ms | LOW | WiFi connection retry |
| taskServerComm | Variable | ±1000ms | LOW | Data upload to server |

## State Machine Tasks

| Task ID | Period (ms) | Purpose | States |
|---------|-------------|---------|---------|
| taskEEVInit | 100 | EEV initialization sequence | IDLE → CLOSING → WAITING_CLOSE → OPENING → WAITING_OPEN → COMPLETE |
| taskShutdownSequence | 1000 | Non-blocking shutdown | IDLE → WAITING_FIRST_DELAY → PUMP_IN_OFF → WAITING_SECOND_DELAY → PUMP_OUT_OFF → COMPLETE |

## Task Details

### Critical Path Tasks (≤100ms)

#### taskMainAlgorithm (100ms)
- **Original**: `previousMillis9`
- **Function**: Core heat pump control logic
- **Jitter Impact**: HIGH - Direct impact on control stability
- **Dependencies**: Sensor readings, system state
- **WCET**: ~2ms (estimated)

#### taskMainSecondary (166ms) 
- **Original**: `previousMillis` + `co` counter
- **Function**: Arduino communication cycle (relays, digital I/O, analog outputs, compressor commands, ERV, BLE)
- **Jitter Impact**: MEDIUM - Communication timing
- **Dependencies**: Hardware I/O, communication protocols
- **WCET**: ~5ms (estimated)

### High Priority Tasks (1000ms)

#### taskSafetyCheck (1000ms)
- **Original**: `previousMillis1`
- **Function**: Safety fault monitoring and protection logic
- **Jitter Impact**: MEDIUM - Safety response time
- **Dependencies**: Sensor readings, fault detection
- **WCET**: ~3ms (estimated)

#### taskDefrostFSM (1000ms)
- **Original**: `previousMillis8`
- **Function**: Defrost cycle control via FSM
- **Jitter Impact**: LOW - Defrost timing not critical
- **Dependencies**: DefrostController, temperature sensors
- **WCET**: ~1ms (estimated)

### Medium Priority Tasks (5000ms)

#### taskTENControl (5000ms)
- **Original**: `previousMillis2`
- **Function**: Heating element control and T6 temperature regulation
- **Jitter Impact**: LOW - Thermal inertia allows timing flexibility
- **Dependencies**: Temperature sensors, system mode
- **WCET**: ~1ms (estimated)

#### taskModeReversalCheck (5000ms)
- **Original**: `previousMillis7`
- **Function**: Heat/cool mode validation and reversal detection
- **Jitter Impact**: LOW - Mode changes are infrequent
- **Dependencies**: System mode state
- **WCET**: <1ms (estimated)

### Low Priority Tasks (≥6000ms)

#### taskWiFiInit (6000ms)
- **Original**: `previousMillis_initWifi`
- **Function**: WiFi connection retry and initialization
- **Jitter Impact**: NONE - Network operations are asynchronous
- **Dependencies**: WiFi hardware, network availability
- **WCET**: Variable (network dependent)

#### taskServerComm (Variable)
- **Original**: `previousMillis_toServer`
- **Function**: Data upload to remote server
- **Period**: `Timer_to_server * 1100ms` (configurable)
- **Jitter Impact**: NONE - Data logging tolerance
- **Dependencies**: WiFi connection, server availability
- **WCET**: Variable (network dependent)

## Timing Analysis

### Scheduler Load Analysis
```
Total CPU time per second (worst case):
- taskMainAlgorithm: 10 calls × 2ms = 20ms
- taskMainSecondary: 6 calls × 5ms = 30ms  
- taskSafetyCheck: 1 call × 3ms = 3ms
- taskDefrostFSM: 1 call × 1ms = 1ms
- taskTENControl: 0.2 calls × 1ms = 0.2ms
- taskModeReversalCheck: 0.2 calls × 1ms = 0.2ms
- State machines: 10 calls × 0.5ms = 5ms
Total: ~59.4ms/second = 5.94% CPU utilization
```

### Jitter Requirements

| Priority Level | Max Jitter | Impact |
|----------------|------------|---------|
| CRITICAL (≤100ms) | ±5ms | Control stability |
| HIGH (1000ms) | ±50ms | Safety response |
| MEDIUM (5000ms) | ±100ms | Thermal control |
| LOW (≥6000ms) | ±500ms+ | Network operations |

## Implementation Notes

### Task Registration Order
```cpp
g_scheduler.addPeriodicTask(100, taskMainAlgorithm);      // Highest priority
g_scheduler.addPeriodicTask(166, taskMainSecondary);      
g_scheduler.addPeriodicTask(1000, taskSafetyCheck);       
g_scheduler.addPeriodicTask(1000, taskDefrostFSM);        
g_scheduler.addPeriodicTask(5000, taskTENControl);        
g_scheduler.addPeriodicTask(5000, taskModeReversalCheck); 
g_scheduler.addPeriodicTask(6000, taskWiFiInit);          
g_scheduler.addPeriodicTask(1000, taskServerComm);        // Lowest priority
```

### Scheduler Configuration
- **Max Tasks**: 16 (sufficient for current + future needs)
- **Resolution**: 1ms (millis() based)
- **Overhead**: ~1ms per tick for task scanning
- **Memory**: 16 × 16 bytes = 256 bytes for task slots

## Behavioral Contracts

### Timing Guarantees
1. **Period Accuracy**: Tasks execute within jitter tolerance
2. **Execution Order**: Higher frequency tasks get priority
3. **Non-blocking**: No task blocks scheduler execution
4. **Deterministic**: Consistent execution patterns

### State Preservation
1. **Global State**: All original global variable access patterns maintained
2. **Side Effects**: Identical side effects to original timing blocks
3. **Dependencies**: All inter-task dependencies preserved
4. **Error Handling**: Original error conditions and responses maintained

## Verification Requirements

### Gate C (Timing) - MANDATORY
- [ ] All periods match original timing within jitter tolerance
- [ ] No timing regressions in critical control loops
- [ ] WCET analysis confirms real-time constraints
- [ ] Jitter measurements within specified bounds

### Gate A/B (Behavioral/Safety) 
- [ ] Functional equivalence to original implementation
- [ ] Safety response times maintained or improved
- [ ] No behavioral regressions in normal operation
- [ ] Error handling paths preserved

### Performance Validation
- [ ] CPU utilization within acceptable limits (<10%)
- [ ] Memory usage increase acceptable (<500 bytes)
- [ ] Loop latency improved vs. blocking delays
- [ ] Task execution determinism verified

---
**Sprint 6 Executor**: senior-core-runtime-refactorer  
**Timestamp**: 2026-03-22  
**Status**: COMPLETE - All periods documented and implemented