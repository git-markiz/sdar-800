#ifndef DOMAIN_SERVICE_CONTRACTS_H
#define DOMAIN_SERVICE_CONTRACTS_H

// Sprint 4 — контракты между доменными сервисами и legacy-слоем.
// Транспорт (Serial2, MQTT) сюда не входит — только данные и политики.

#include <Arduino.h>

/// Снимок уставок вентиляции (источник: глобалы fan_pr, fan_v, airflow_* — см. migration).
struct AirflowPolicySnapshot {
  int fan_supply_percent;
  int fan_exhaust_percent;
  int min_health_percent;
  int max_limit_percent;
};

/// Снимок политики влажности (источник: humidity_control.ino / setup defaults).
struct HumidityPolicySnapshot {
  float target_min;
  float target_max;
  float hysteresis;
  float humidity_inside;
  float humidity_outside;
};

/// Ограничение частоты компрессора (чистая функция, без I/O).
struct CompressorLimits {
  int hz_requested;
  int hz_min;
  int hz_max;
};

#endif
