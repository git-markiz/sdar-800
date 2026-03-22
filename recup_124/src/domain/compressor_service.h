#ifndef COMPRESSOR_SERVICE_H
#define COMPRESSOR_SERVICE_H

#include <Arduino.h>
#include "contracts/domain_service_contracts.h"

// Чистые функции ограничения частоты (без I/O). Перенос HZ1 из loop — в следующих шагах S4.
namespace CompressorService {

inline int clampHz(int hz, int hz_min, int hz_max) {
  if (hz < hz_min) {
    return hz_min;
  }
  if (hz > hz_max) {
    return hz_max;
  }
  return hz;
}

inline int applyLimits(const CompressorLimits& lim) {
  return clampHz(lim.hz_requested, lim.hz_min, lim.hz_max);
}

}  // namespace CompressorService

#endif
