// src/crash_info.h
// KnightOS langkah 2: data reset terakhir untuk ditampilkan di OLED (diisi wdt_diag.h saat boot).
#pragma once
#include <stdint.h>

#define CRASH_SHOW_MS    60000UL    // setelah boot: tampil penuh selama ini
#define CRASH_REPEAT_MS 120000UL    // sesudahnya muncul lagi tiap selang ini...
#define CRASH_PEEK_MS     5000UL    // ...selama ini

struct CrashView {
  bool     valid = false;   // boot ini terjadi karena reset otomatis
  bool     fault = false;   // true = CRASH (HardFault, PC ada), false = HANG (watchdog, PC tidak ada)
  uint32_t stage = 0;       // tahap Core 0 terakhir (0 = tidak diketahui)
  uint32_t pc    = 0;
  int      core  = -1;      // core yang crash (-1 = tidak diketahui)
  uint32_t count = 0;       // reset beruntun
};
inline CrashView g_crash;

static inline bool crashScreenDue(uint32_t now) {
  if (!g_crash.valid || now < 4000U) return false;   // 4 dtk pertama: Knight bingung
  return now < CRASH_SHOW_MS || (now % CRASH_REPEAT_MS) < CRASH_PEEK_MS;
}

static inline const char* crashStageName(uint32_t s) {
  switch (s) {
    case 1:  return "KURAS USB";
    case 2:  return "SERIAL/WEB";
    case 3:  return "PROTEKSI";
    case 4:  return "DAYA LAYAR";
    case 5:  return "SIMPAN FLASH";
    case 6:  return "SIKLUS LAYAR";
    case 7:  return "SERVIS OLED";
    case 61: return "GAMBAR OLED";
    case 62: return "HASH FRAME";
    case 63: return "KIRIM I2C OLED";
    case 64: return "SELESAI KIRIM";
    case 66: return "USB SETELAH LAYAR";
    case 99: return "CORE1 MACET";
    case 101: case 102: case 103: case 104: case 105: return "PERINTAH PANEL";
    case 120: return "KIRIM I2C";
    case 121: return "SELESAI I2C";
    case 110: case 111: return "PULIHKAN I2C";
    default: return "TIDAK DIKETAHUI";
  }
}
