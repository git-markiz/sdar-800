#include "defrost_service.h"

extern DefrostController defrost_controller;

DefrostOutput DefrostService::update(uint32_t now_ms, const DefrostInput& in) {
  return defrost_controller.update(now_ms, in);
}

DefrostState DefrostService::currentState() const {
  return defrost_controller.getCurrentState();
}

void DefrostService::requestStart() {
  defrost_controller.start();
}

void DefrostService::requestStop() {
  defrost_controller.stop();
}

DefrostService g_defrost_service;
