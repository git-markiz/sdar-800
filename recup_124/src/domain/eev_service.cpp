#include "eev_service.h"

extern EEVController eev_controller;

EevState EevService::state() const {
  return eev_controller.getState();
}

void EevService::setDefrostTargetPosition(int position) {
  eev_controller.setDefrostTargetPosition(position);
}

int EevService::defrostTargetPosition() const {
  return eev_controller.getDefrostTargetPosition();
}

EevService g_eev_service;
