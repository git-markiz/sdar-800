#ifndef DEFROST_SERVICE_H
#define DEFROST_SERVICE_H

#include <Arduino.h>
#include "../../DefrostController.h"

// Фасад над глобальным DefrostController (recup_124.ino). Без Serial/MQTT.
class DefrostService {
 public:
  DefrostOutput update(uint32_t now_ms, const DefrostInput& in);
  DefrostState currentState() const;
  void requestStart();
  void requestStop();
};

extern DefrostService g_defrost_service;

#endif
