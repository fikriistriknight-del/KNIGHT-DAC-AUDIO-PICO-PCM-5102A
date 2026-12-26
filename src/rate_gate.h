// src/rate_gate.h
// Sample rate baru dari HP dipakai hanya setelah STABIL 200 ms. Selama menunggu, musik di-fade-out (senyap).
#pragma once
#include <stdint.h>

#define RATE_STABLE_MS 200U

struct RateGate {
  uint32_t stable = 0, cand = 0, sinceMs = 0;

  inline __attribute__((always_inline)) uint32_t update(uint32_t raw, uint32_t nowMs) {
    if (stable == 0U) stable = cand = raw;                 // nilai pertama langsung dipakai
    if (raw != cand) { cand = raw; sinceMs = nowMs; }      // berubah: hitung ulang dari nol
    if (cand != stable && (uint32_t)(nowMs - sinceMs) >= RATE_STABLE_MS) stable = cand;
    return stable;
  }
  inline __attribute__((always_inline)) bool pending() const { return cand != stable; }
};
