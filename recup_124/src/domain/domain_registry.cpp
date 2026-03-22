#include "domain_registry.h"
#include "defrost_service.h"
#include "eev_service.h"
#include "airflow_service.h"
#include "humidity_service.h"

void domain_registry_init() {
  (void)g_defrost_service;
  (void)g_eev_service;
  (void)g_airflow_service;
  (void)g_humidity_service;
  Serial.println(F("[S4] domain layer: facades linked (Defrost/EEV/Airflow/Humidity; Compressor: header-only)"));
}
