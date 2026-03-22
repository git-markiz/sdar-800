# S5 — Migration Diff

**Executor:** middle-config-governance-engineer  
**Scope:** Config governance only; no domain logic change; S4 contracts preserved.

---

## 1. Migration Strategy

S5 артефакты — **документация и нормализация**. Реализация ConfigStore как единого модуля — опциональная фаза; текущий flow остаётся behavioral equivalent.

---

## 2. File-Level Diff (Minimal)

| File | Change | Risk |
|------|--------|------|
| `docs/S5_CONFIG_STORE_SCHEMA.md` | **New** — schema spec | None |
| `docs/S5_PRECEDENCE_POLICY.md` | **New** — precedence rules | None |
| `docs/S5_PERSISTENCE_VALIDATION_REPORT.md` | **New** — report | None |
| `docs/S5_MIGRATION_DIFF.md` | **New** — this file | None |

**Исходники:** без изменений в scope S5 (документация).

---

## 3. Optional Future Migration (Out of Scope S5)

| Component | Current | Future (optional) |
|-----------|----------|------------------|
| ConfigStore module | N/A | `src/config/config_store.h/.cpp` — facade over SdConfigAdapter + defaults + runtime |
| Humidity/airflow in SD | Not stored | Add `/humidity.txt` or extend eng_soft |
| Validation in ParseSet | Minimal | Add clamp before assignment |
| EEPROM/Preferences | Not used | For runtime-only params if no SD |

---

## 4. S4 Contract Preservation

| Contract | Location | S5 Impact |
|----------|----------|-----------|
| AirflowPolicySnapshot | domain_service_contracts.h | None — schema documents mapping |
| HumidityPolicySnapshot | domain_service_contracts.h | None |
| CompressorLimits | domain_service_contracts.h | None |

**Gate D:** Contracts unchanged. ConfigStore schema aligns with existing data flow.

---

## 5. Feature Flags

- `FF_S2_CONFIG_ADAPTER`: remains 0 by default; S5 does not enable or remove.
- No new flags introduced in S5 docs-only phase.

---

## 6. Test Coverage for Precedence

Рекомендуемые тест-кейсы (для verifier-behavioral-regression):

1. **Default-only:** SD absent → all values from local_config/humidity_control.
2. **SD override:** custom.txt present → Cust values override defaults.
3. **Runtime override:** UART/MQTT Set= → runtime wins until restart.
4. **Restart:** No SD write after runtime change → fallback to SD or default.
5. **Invalid value:** T_goal=200 in SD → clamp or reject; no crash.
