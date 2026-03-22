#include "airflow_service.h"

extern int fan_pr;
extern int fan_v;
extern int airflow_min_health;
extern int airflow_max_limit;

AirflowPolicySnapshot AirflowService::snapshot() const {
  AirflowPolicySnapshot s;
  s.fan_supply_percent = fan_pr;
  s.fan_exhaust_percent = fan_v;
  s.min_health_percent = airflow_min_health;
  s.max_limit_percent = airflow_max_limit;
  return s;
}

AirflowService g_airflow_service;
