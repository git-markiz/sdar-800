# S5 — Persistence & Validation Report

**Executor:** middle-config-governance-engineer  
**Date:** 2026-03-22

---

## 1. Persistence Summary

| Config Block | Persists across restart? | Mechanism |
|--------------|--------------------------|------------|
| Customer | Yes | SD /custom.txt |
| Eng Soft | Yes | SD /eng_soft.txt |
| Eng Hard | Yes | SD /eng_hard.txt |
| Heat table | Yes | SD /heat_table.txt |
| Cool table | Yes | SD /cool_table.txt |
| Humidity/airflow | **No** | No SD file; MQTT runtime only |
| WiFi/stID | Yes | SD /wifi.txt, /stID.txt |

---

## 2. Current Persistence Flow

1. **Startup:** SD.begin() → local_config() → readFile each config → ParseSet → legacy globals
2. **Runtime:** UART/MQTT/HTTP → parseSetLegacy/processConfigUpdate → ParseSet or g_config_adapter.saveConfig
3. ** saveConfig (FF_S2_CONFIG_ADAPTER=1):** writeConfigFile(type, data) → SD; then loadConfig to apply
4. **HTTP Set=:** Send_data_to_server response → write to SD file → ParseSet

**Restart criterion:** Config survives if written to SD. Runtime-only changes (e.g. MQTT humidity_target_min) are lost.

---

## 3. Validation Coverage

### 3.1 SdConfigAdapter (sd_config_adapter.cpp)

| Config | Validator | Clamp/Reject |
|--------|-----------|--------------|
| Customer | validateCustomerConfig | T_goal [-20,50], modeHP [1,2]; reject invalid |
| Eng Soft | validateEngineeringSoftConfig | timer_to_server [1,3600], fan_pr/fan_v [0,100]; reject invalid |
| Eng Hard | validateEngineeringHardConfig | Always true |
| TemperatureTable | validateTemperatureTable | Values [-50,100]; reject invalid |

**Gap:** Eng soft validates only 3 fields; others (F1_min/max, T0_min, etc.) not validated in adapter.

### 3.2 ParseSet (communication.ino)

- **No explicit validation.** Invalid values propagate to globals.
- **Format check:** amount >= N for each block; else deleteFile(SD, path).
- **Risk:** Out-of-range values can affect control loop.

### 3.3 humidity_control.ino handleHumidityCommands

- `humidity_target_min`: constrain(20, 50)
- `humidity_target_max`: constrain(40, 70)
- `airflow_min_health`: constrain(20, 50)
- `airflow_max_limit`: constrain(60, 100)

---

## 4. Error Policy (Recommendation)

| Event | Action |
|-------|--------|
| Parse fail | Keep last valid; increment parse_errors_; log last_error_ |
| Out-of-range | Clamp to [min,max]; do not reject entire block |
| SD not available | Use defaults; do not block startup |
| Unknown config type | Fallback to parseSetLegacy |

**Invariant:** Invalid values must not crash control loop; clamp or retain last valid.

---

## 5. Behavioral Equivalence

- **Current:** Values flow defaults → SD → runtime → legacy globals → domain services (AirflowPolicySnapshot, HumidityPolicySnapshot via extern).
- **S5 scope:** Document and normalize; no change to data flow unless explicit migration.
- **Gate D:** Domain contracts unchanged; ConfigStore schema maps to existing structures.

---

## 6. Observability

- SdConfigAdapter: getLastError(), getParseErrors(), getConfigsLoaded(), getConfigsSaved()
- Runtime changes: trace via FF_S2_TRACE_COMPARE; CommandTracer for config commands
