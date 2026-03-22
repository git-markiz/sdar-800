#include "humidity_service.h"

extern float humidity_target_min;
extern float humidity_target_max;
extern float humidity_hysteresis;
extern float humidity_inside;
extern float humidity_outside;

HumidityPolicySnapshot HumidityService::snapshot() const {
  HumidityPolicySnapshot s;
  s.target_min = humidity_target_min;
  s.target_max = humidity_target_max;
  s.hysteresis = humidity_hysteresis;
  s.humidity_inside = humidity_inside;
  s.humidity_outside = humidity_outside;
  return s;
}

HumidityService g_humidity_service;
