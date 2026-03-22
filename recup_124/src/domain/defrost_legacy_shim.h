#ifndef DEFROST_LEGACY_SHIM_H
#define DEFROST_LEGACY_SHIM_H

// Единая точка доступа к FSM оттайки: legacy `defrost_controller` или `g_defrost_service` (Sprint 4).
// Подключать после объявления `extern DefrostController defrost_controller` в скетче (recup_124.ino).

#include "domain_feature_flags.h"
#include "../../DefrostController.h"

#if FF_S4_DEFROST_SERVICE
#include "defrost_service.h"
#endif

#if FF_S4_DEFROST_SERVICE
#define DEFROST_GET_STATE() (g_defrost_service.currentState())
#define DEFROST_START() (g_defrost_service.requestStart())
#define DEFROST_STOP() (g_defrost_service.requestStop())
#define DEFROST_UPDATE(t, d) (g_defrost_service.update((t), (d)))
#else
#define DEFROST_GET_STATE() (defrost_controller.getCurrentState())
#define DEFROST_START() (defrost_controller.start())
#define DEFROST_STOP() (defrost_controller.stop())
#define DEFROST_UPDATE(t, d) (defrost_controller.update((t), (d)))
#endif

#endif
