#pragma once
#include <stdint.h>
// LED bawaan Pico (0.9.1): berdenyut mengikuti musik, atau berkedip N kali sebagai kode error. Logika murni.
enum { LED_OK = 0, LED_ERR_UNDERRUN, LED_ERR_LATE, LED_ERR_RING, LED_ERR_LOAD, LED_ERR_SENSOR, LED_ERR_RESET, LED_ERR_OLED };
#define LED_ON_MS    200U
#define LED_OFF_MS   250U
#define LED_PAUSE_MS 1500U
struct LedState {
  uint8_t  code = LED_OK;
  uint32_t start = 0;
  static uint32_t cycleMs(uint8_t n) { return n * (LED_ON_MS + LED_OFF_MS) + LED_PAUSE_MS; }
  // err: error saat ini; vu: 0..1000. Hasil: kecerahan 0..255.
  uint8_t step(uint32_t now, uint8_t err, bool playing, uint32_t vu) {
    // Kode yang sedang berkedip diselesaikan minimal 2 putaran agar sempat dihitung.
    if (err != code && (code == LED_OK || now - start >= 2U * cycleMs(code))) { code = err; start = now; }
    if (code != LED_OK) {
      const uint32_t t = (now - start) % cycleMs(code);
      return (t < code * (LED_ON_MS + LED_OFF_MS) && t % (LED_ON_MS + LED_OFF_MS) < LED_ON_MS) ? 255 : 0;
    }
    if (!playing) return 4;                               // redup: alat menyala
    if (vu > 1000U) vu = 1000U;
    return (uint8_t)(4U + vu * vu * 251U / 1000000U);     // kuadrat: denyutnya lebih terasa
  }
};
