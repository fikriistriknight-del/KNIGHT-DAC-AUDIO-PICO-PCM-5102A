#pragma once
// Auto play setelah reset karena crash + "cabut-colok" otomatis bila stream macet. Tidak menyentuh jalur audio.
#include <Adafruit_TinyUSB.h>
#include "config.h"
#include "wdt_diag.h"
#define AP_WAS_PLAYING 0x504C4159UL
static uint32_t __uninitialized_ram(s_apFlag);   // selamat dari reset watchdog
static const uint8_t AP_HID_DESC[] = { TUD_HID_REPORT_DESC_CONSUMER() };
static Adafruit_USBD_HID s_apHid;
static bool s_apArmed = false;

static inline void autoPlayUsbBegin() {
  s_apHid.setPollInterval(4);
  s_apHid.setReportDescriptor(AP_HID_DESC, sizeof(AP_HID_DESC));
  s_apHid.begin();
}
static inline void autoPlayBoot() {      // setelah loadExtra()
  s_apArmed = g_resetByWdt && s_apFlag == AP_WAS_PLAYING && g_autoPlaySec > 0 && g_wdtCount < 2;
}
static inline void autoPlayTick(uint32_t now) {
  static uint32_t mountedAt = 0, releaseAt = 0;
  const uint32_t snd = g_lastSoundMs;
  const bool sound = snd != 0 && (uint32_t)(now - snd) < 5000U;
  if (!s_apArmed) s_apFlag = sound ? AP_WAS_PLAYING : 0;
  if (releaseAt && (int32_t)(now - releaseAt) >= 0 && s_apHid.ready()) {
    s_apHid.sendReport16(0, 0);
    releaseAt = 0;
  }
  if (!s_apArmed) return;
  if (snd != 0) { s_apArmed = false; return; }          // suara sudah jalan sendiri
  if (!TinyUSBDevice.mounted()) { mountedAt = 0; return; }
  if (!mountedAt) mountedAt = now | 1U;
  if ((uint32_t)(now - mountedAt) < g_autoPlaySec * 1000U || !s_apHid.ready()) return;
  s_apHid.sendReport16(0, 0x00B0);                      // PLAY saja (bukan Play/Pause)
  releaseAt = (now + 100U) | 1U;
  g_aksiUntil = (now + 3000U) | 1U;
  s_apArmed = false;
}

// v0.8.5: tombol BOOTSEL = Play/Pause HP (HID consumer). Membaca BOOTSEL menjeda Core 1 sekejap.
static inline void bootselTick(uint32_t now) {
  static uint32_t last = 0;
  static bool prev = false, sent = false;
  if ((uint32_t)(now - last) < 50U) return;            // 20x per detik, sekaligus debounce
  last = now;
  const bool down = BOOTSEL;
  if (down && !prev && s_apHid.ready()) {
    s_apHid.sendReport16(0, 0x00CD);                   // Play/Pause
    sent = true;
  } else if (!down && sent && s_apHid.ready()) {
    s_apHid.sendReport16(0, 0);                        // lepas tombol
    sent = false;
  }
  prev = down;
}

// Stream terbuka tetapi paket berhenti 3 detik -> lepas-pasang USB sendiri (sekali per kejadian).
static inline void usbStallRecover(uint32_t now) {
  static bool detached = false, used = false;
  static uint32_t offAt = 0;
  if (detached) {
    if ((uint32_t)(now - offAt) >= 1000U) { TinyUSBDevice.attach(); detached = false; }
    return;
  }
  if (!g_shared.streamActive.load() || TinyUSBDevice.suspended()) { g_lastRxMs = now; return; }
  if ((uint32_t)(now - g_lastRxMs) < 8000U) { if (g_diag.rxBytes.load()) used = false; return; }
  if (used) return;
  used = true; detached = true; offAt = now;
  g_shared.streamActive.store(false);
  TinyUSBDevice.detach();
}
