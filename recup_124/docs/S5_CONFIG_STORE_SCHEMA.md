# S5 — ConfigStore Schema

**Executor:** middle-config-governance-engineer  
**Scope:** Unified config keys, types, constraints. Compatible with domain contracts (S4).

---

## 1. Schema Version

| Field | Value |
|-------|-------|
| Schema version | `1` |
| Backward compat | Yes (legacy ParseSet/SD file format preserved) |

---

## 2. Namespaces & Keys

### 2.1 Customer (`Cust` / custom.txt)

| Key | Type | Min | Max | Default | Notes |
|-----|------|-----|-----|---------|-------|
| SET_ON | bool | 0 | 1 | 0 (recup_124) / 1 (local_config) | Conflicts: recup_124=0, local_config=1 |
| T_goal | int | -20 | 50 | 30 (recup) / 33 (local) | Target temperature °C |
| modeHP | int | 1 | 2 | 1 | 1=heat, 2=cool |

**Source enum:** `defaults` (local_config/recup), `sd` (custom.txt), `runtime` (UART/MQTT/HTTP Set=).

---

### 2.2 Engineering Soft (`Eng_Soft` / eng_soft.txt)

| Key | Type | Min | Max | Default | Notes |
|-----|------|-----|-----|---------|-------|
| Timer_to_server | int | 1 | 3600 | 10 | Server poll interval |
| T0_min | int | -50 | 50 | -40 | T0 lower limit |
| T2_min | int | -50 | 50 | 2 | T2 lower limit |
| T4_min | int | -50 | 50 | -14 | T4 lower limit |
| T6_max | int | 0 | 100 | 50 | T6 upper limit |
| T8_max | int | 0 | 100 | 90 | T8 upper limit |
| T3_T2_min | int | 0 | 20 | 2 | Defrost delta min |
| T3_T2_max | int | 0 | 30 | 10 | Defrost delta max |
| T6_T5_max | int | 0 | 50 | 20 | T6-T5 max |
| Timer_OttaikaSTART | int | 0 | 7200 | 180 | Defrost timer start |
| Timer_OttaikaSTOP | int | 0 | 600 | 10 | Defrost timer stop |
| Permit_Ottaika_StartOnDeT | bool | 0 | 1 | 1 | Defrost on delta-T |
| Permit_Ottaika_StartOnTimer | bool | 0 | 1 | 1 | Defrost on timer |
| T2_onOttaika_max | int | 0 | 50 | 32 | T2 limit during defrost |
| ERV_mode | int | 1 | 2 | 2 | 1=table, 2=superheat |
| F1_max | int | 0 | 100 | 85 | Compressor max freq |
| F1_min | int | 0 | 100 | 30 | Compressor min freq |
| com_speed | int | 1 | 50 | 5 | Compressor ramp speed |
| **fan_pr** | int | 0 | 100 | 50 | Supply fan % → AirflowPolicySnapshot |
| **fan_v** | int | 0 | 100 | 50 | Exhaust fan % → AirflowPolicySnapshot |
| T0_min_to_Dogrev | int | -50 | 50 | -15 | T0 heating limit |
| comp2_timeout | int | 1 | 120 | 10 | Async comp delay |
| flow_timeout | int | 1 | 120 | 10 | Flow sensor delay |
| TENs | bool | 0 | 1 | 0 | Heater enable |
| dogrevT6 | bool | 0 | 1 | 0 | T6 heating from CO |

---

### 2.3 Humidity/Airflow (not in SD today — runtime only)

| Key | Type | Min | Max | Default | Notes |
|-----|------|-----|-----|---------|-------|
| humidity_target_min | float | 20 | 50 | 40.0 | → HumidityPolicySnapshot |
| humidity_target_max | float | 40 | 70 | 60.0 | → HumidityPolicySnapshot |
| humidity_hysteresis | float | 0.5 | 5.0 | 2.0 | → HumidityPolicySnapshot |
| airflow_min_health | int | 20 | 50 | 30 | → AirflowPolicySnapshot |
| airflow_max_limit | int | 60 | 100 | 80 | → AirflowPolicySnapshot |

**Current source:** humidity_control.ino defaults + recup_124 setup overwrite + MQTT runtime. **Not** in SD files.

---

### 2.4 Engineering Hard (`Eng_Hard` / eng_hard.txt)

| Key | Type | Allowed | Default | Notes |
|-----|------|---------|---------|-------|
| isT0..isT11 | bool | 0/1 | 1 (SD) / 0 (local) | Sensor enables |
| is_comp1 | bool | 0/1 | 1 | Inverter comp present |
| is_comp2 | bool | 0/1 | 0 | Sync comp present |
| is_PLo | bool | 0/1 | 0 | Low pressure sensor |

---

### 2.5 Tables (heat_table.txt, cool_table.txt)

| Key | Type | Min | Max | Count | Notes |
|-----|------|-----|-----|-------|-------|
| heat_table | int[] | -50 | 100 | 48 | Evaporator table |
| cool_table | int[] | -50 | 100 | 48 | Condenser table |

---

## 3. Domain Contract Mapping (S4)

| Contract | Source Keys |
|----------|-------------|
| **AirflowPolicySnapshot** | fan_pr, fan_v, airflow_min_health, airflow_max_limit |
| **HumidityPolicySnapshot** | humidity_target_min, humidity_target_max, humidity_hysteresis, humidity_inside, humidity_outside |
| **CompressorLimits** | F1_max, F1_min (from eng_soft) |

**Invariant:** ConfigStore must supply values compatible with these contracts. No structural changes to contracts.

---

## 4. Validation Policy

- **On parse:** If value out of range → clamp to [min,max]; log `last_error_`; do not apply invalid block.
- **On runtime set:** Same; invalid values clamped, control loop never receives invalid data.
- **Error policy:** Invalid values do not crash; fallback to last valid or default for that source.

---

## 5. Schema File Locations

- Customer/Eng: `src/io/sd_config_adapter.h` (CustomerConfig, EngineeringSoftConfig, EngineeringHardConfig)
- Humidity/Airflow: `humidity_control.ino` (globals), `domain/contracts/domain_service_contracts.h` (snapshots)
