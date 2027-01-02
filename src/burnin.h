#pragma once
// Anti burn-in: Knight turun ke bawah, teks menyeberang, Knight naik di sisi lain.
#include <stdint.h>
#define BURN_PERIOD_MS 60000UL
#define BURN_ANIM_MS   1800UL
struct BurnFrame { bool kanan; int y; int tx; };   // y: 0..drop
struct BurnIn {
  uint32_t t0 = 0; bool flip = false, run = false;
  static int ease(int a, int b, uint32_t t, uint32_t d) {
    const int32_t p = (int32_t)(t * 256U / d), s = (p * p * (768 - 2 * p)) >> 16;
    return a + (int)((b - a) * s / 256);
  }
  BurnFrame step(uint32_t now, bool baseKanan, int txLeftSide, int txRightSide, int drop, bool hold) {
    if (!run && (uint32_t)(now - t0) >= BURN_PERIOD_MS && !hold) { run = true; t0 = now; }
    uint32_t t = now - t0;
    if (run && (t >= BURN_ANIM_MS || hold)) { run = false; if (!hold) flip = !flip; t0 = now; }
    const bool k = baseKanan != flip;
    const int from = k ? txRightSide : txLeftSide, to = k ? txLeftSide : txRightSide;
    if (!run) return { k, 0, from };
    const uint32_t a = BURN_ANIM_MS / 3;
    if (t < a)     return { k, ease(0, drop, t, a), from };
    if (t < 2 * a) return { k, drop, ease(from, to, t - a, a) };
    return { !k, ease(drop, 0, t - 2 * a, a), to };
  }
};
