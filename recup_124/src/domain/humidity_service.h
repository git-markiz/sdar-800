#ifndef HUMIDITY_SERVICE_H
#define HUMIDITY_SERVICE_H

#include <Arduino.h>
#include "contracts/domain_service_contracts.h"

class HumidityService {
 public:
  HumidityPolicySnapshot snapshot() const;
};

extern HumidityService g_humidity_service;

#endif
