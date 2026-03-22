#ifndef EEV_SERVICE_H
#define EEV_SERVICE_H

#include <Arduino.h>
#include "../../eev_controller.h"

// Фасад над глобальным EEVController. Логика остаётся в eev_controller.cpp.
class EevService {
 public:
  EevState state() const;
  void setDefrostTargetPosition(int position);
  int defrostTargetPosition() const;
};

extern EevService g_eev_service;

#endif
