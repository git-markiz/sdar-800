# S5 — Precedence Policy

**Executor:** middle-config-governance-engineer  
**Rule:** `defaults < SD < runtime command`

---

## 1. Source Hierarchy

| Priority | Source | When applied | Persistence |
|----------|--------|--------------|-------------|
| 1 (low) | **defaults** | local_config(), humidity_control.ino, recup_124.ino globals | N/A (code) |
| 2 | **SD** | setup(): readFile → ParseSet for each config file | Survives restart (SD files) |
| 3 (high) | **runtime** | UART, MQTT, HTTP Set=, parseSetLegacy | Lost on restart unless written to SD |

**Determinism:** Higher priority overwrites lower. Same source = last write wins.

---

## 2. Startup Order (current)

```
1. local_config()           → sets all defaults
2. readFile(SD, custom.txt)  → ParseSet (overrides Cust)
3. readFile(SD, eng_soft.txt) → ParseSet (overrides Eng_Soft)
4. readFile(SD, eng_hard.txt) → ParseSet (overrides Eng_Hard)
5. readFile(SD, heat_table.txt) → ParseSet
6. readFile(SD, cool_table.txt) → ParseSet
7. recup_124 setup block    → humidity_target_min/max, airflow_min_health/max_limit (overrides humidity_control defaults)
```

**Conflict:** recup_124.ino lines 454–458 overwrite humidity_control.ino defaults after SD load. SD does not contain humidity/airflow; only local defaults + runtime MQTT.

---

## 3. Precedence Rules (deterministic)

| Scenario | Result |
|----------|--------|
| Default only | Use default |
| Default + SD (file exists) | Use SD value |
| Default + SD + runtime | Use runtime value until restart |
| Runtime without SD write | Lost on restart; falls back to SD or default |
| SD file missing | Use default (no error) |
| Invalid value in any source | Clamp to valid range; do not propagate invalid |

---

## 4. Conflict Resolution

- **Same key, multiple runtime updates:** Last applied wins.
- **SD vs runtime during runtime:** Runtime takes effect immediately; SD is only read at startup.
- **FF_S2_CONFIG_ADAPTER=0:** SdConfigAdapter not used; flow goes through ParseSet → legacy globals. Precedence order unchanged.

---

## 5. Test Cases for Precedence

| # | Scenario | Expected |
|---|----------|----------|
| 1 | No SD, no runtime | All defaults from local_config / humidity_control |
| 2 | SD custom.txt exists, Cust;1;33;1 | SET_ON=1, T_goal=33, modeHP=1 |
| 3 | SD eng_soft.txt, fan_pr=70 | fan_pr=70 after load |
| 4 | Runtime Set Eng_Soft fan_pr=80 | fan_pr=80 until restart |
| 5 | Restart after runtime fan_pr=80, no SD write | fan_pr from SD or default |
| 6 | Invalid T_goal=200 in SD | Clamp to 50; validation rejects or clamps |
| 7 | humidity_target_min via MQTT | Applied; lost on restart (no SD) |

---

## 6. Humidity/Airflow Special Case

- **Not in SD** today. Precedence: defaults (humidity_control + recup setup) < runtime (MQTT).
- **Future:** Optional SD file `humidity.txt` or extend eng_soft — would insert between defaults and runtime.
