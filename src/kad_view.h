// src/kad_view.h (0.8.1) — data bersama layar/serial; tanpa akses hardware ADC.
#pragma once
#include <Arduino.h>
#include "kad_logic.h"
static KadState g_kad;                      // hanya Core 0
static float    s_kadRxMv[2] = {0, 0};
static bool     g_scopeOn = false;          // osiloskop: bawaan OFF, hanya di RAM
static int16_t  g_scopeL[KAD_SCOPE_N] = {0}, g_scopeR[KAD_SCOPE_N] = {0};   // mV di pin ADC
struct HpBatt {                             // baterai HP kiriman web; basi setelah 5 menit
  uint8_t pct = 0; uint32_t atMs = 0;
  bool fresh(uint32_t now) const { return atMs && (uint32_t)(now - atMs) < 300000UL; }
};
static HpBatt g_hpBatt;
static void (*g_kadAbortHook)() = nullptr;
// analogReadTemp() memakai ADC yang sama: hentikan dulu tangkapan yang sedang jalan.
static inline int kadSafeTemp() { if (g_kadAbortHook) g_kadAbortHook(); return (int)analogReadTemp(); }
