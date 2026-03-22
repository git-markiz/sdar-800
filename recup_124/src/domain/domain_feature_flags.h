#ifndef DOMAIN_FEATURE_FLAGS_H
#define DOMAIN_FEATURE_FLAGS_H

// Sprint 4 — доменные сервисы (Defrost / EEV / Compressor / Airflow / Humidity).
// По умолчанию всё выключено: поведение идентично до внедрения S4.

#ifndef FF_S4_DOMAIN_LAYER
#define FF_S4_DOMAIN_LAYER 0
#endif

// Будущие узкие флаги (миграция по одному контуру):
#ifndef FF_S4_DEFROST_SERVICE
#define FF_S4_DEFROST_SERVICE 0
#endif
#ifndef FF_S4_EEV_SERVICE
#define FF_S4_EEV_SERVICE 0
#endif
#ifndef FF_S4_COMPRESSOR_SERVICE
#define FF_S4_COMPRESSOR_SERVICE 0
#endif
#ifndef FF_S4_AIRFLOW_SERVICE
#define FF_S4_AIRFLOW_SERVICE 0
#endif
#ifndef FF_S4_HUMIDITY_SERVICE
#define FF_S4_HUMIDITY_SERVICE 0
#endif

#endif
