// src/vu_comp.h
// Kompensasi VU terhadap volume HP (hanya tampilan, Core 0): jarum mengikuti isi lagu, bukan posisi volume.
#pragma once
#include <stdint.h>
#include <math.h>

#define VU_COMP_MAX_01DB 600     // penguatan tampilan dibatasi 60 dB

// milli  : VU biasa (0..1000), sudah terpengaruh volume
// peakQ27: puncak yang sama dalam resolusi penuh (1<<27 = skala penuh)
// vol01dB: volume HP dalam 0,1 dB (0 = penuh, -960 = minimum)
static inline uint32_t vuCompensate(uint32_t milli, int32_t peakQ27, int32_t vol01dB) {
  if (vol01dB >= 0) return milli;
  if (vol01dB <= -960 || peakQ27 <= 0) return 0U;
  const int32_t boost = (-vol01dB > VU_COMP_MAX_01DB) ? VU_COMP_MAX_01DB : -vol01dB;
  const float v = (float)peakQ27 * (1000.0f / 134217728.0f) * powf(10.0f, (float)boost / 200.0f);
  return v >= 1000.0f ? 1000U : (uint32_t)(v + 0.5f);
}
