#ifndef AIRFLOW_SERVICE_H
#define AIRFLOW_SERVICE_H

#include <Arduino.h>
#include "contracts/domain_service_contracts.h"

// Снимок уставок вентиляции из глобалов (humidity_control / var).
class AirflowService {
 public:
  AirflowPolicySnapshot snapshot() const;
};

extern AirflowService g_airflow_service;

#endif
