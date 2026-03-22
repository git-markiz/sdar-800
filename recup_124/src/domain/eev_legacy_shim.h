#ifndef EEV_LEGACY_SHIM_H
#define EEV_LEGACY_SHIM_H

// S4: Единая точка доступа к EEV — legacy eev_controller или g_eev_service.
// Подключать после объявления extern EEVController eev_controller (recup_124.ino).

#include "domain_feature_flags.h"

#if FF_S4_EEV_SERVICE
#include "eev_service.h"
#endif

#if FF_S4_EEV_SERVICE
#define EEV_SET_DEFROST_TARGET_POSITION(pos) (g_eev_service.setDefrostTargetPosition(pos))
#define EEV_GET_STATE() (g_eev_service.state())
#else
#define EEV_SET_DEFROST_TARGET_POSITION(pos) (eev_controller.setDefrostTargetPosition(pos))
#define EEV_GET_STATE() (eev_controller.getState())
#endif

// forceState, update, isCompressorAllowedToChange — пока только legacy (EevService не реализует)
#define EEV_FORCE_STATE(s) (eev_controller.forceState(s))
#define EEV_UPDATE(s, c) (eev_controller.update((s), (c)))
#define EEV_IS_COMPRESSOR_ALLOWED(s) (eev_controller.isCompressorAllowedToChange(s))

#endif
