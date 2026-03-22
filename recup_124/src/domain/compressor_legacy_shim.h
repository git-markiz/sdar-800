#ifndef COMPRESSOR_LEGACY_SHIM_H
#define COMPRESSOR_LEGACY_SHIM_H

// S4: Единая точка доступа к частоте компрессора (HZ1).
// Подключать после объявления int HZ1 (recup_124.ino).
// При FF_S4_COMPRESSOR_SERVICE=0 — прямое присвоение HZ1 (поведение = baseline).

#include "domain_feature_flags.h"

#if FF_S4_COMPRESSOR_SERVICE
// TODO: CompressorService.setHz() когда реализован
#define COMPRESSOR_SET_HZ(hz) (HZ1 = (hz))
#else
#define COMPRESSOR_SET_HZ(hz) (HZ1 = (hz))
#endif

#endif
