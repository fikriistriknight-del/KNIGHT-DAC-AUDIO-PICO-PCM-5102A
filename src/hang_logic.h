// src/hang_logic.h — logika murni pencatat macet Core 0 (tanpa hardware, diuji di host: tests/test_hang.cpp)
#pragma once
#include <stdint.h>
#include <stdio.h>

#define HANG_STALL_US   3000000UL   // di bawah watchdog 5 s, jadi sempat tercatat
#define HANG_TICK_US     500000UL
#define HANG_MAGIC      0x4B48414EUL

struct HangRec {
  uint32_t magic;       // HANG_MAGIC = aliveMs/aliveCheck sah
  uint32_t aliveMs;     // uptime saat loop() Core 0 terakhir berjalan
  uint32_t snap;        // HANG_MAGIC = potret di bawah ini sah
  uint32_t stallMs;     // lama sudah macet saat dipotret
  uint32_t pc, lr;      // alamat kode yang sedang dijalankan Core 0
  uint32_t irq;         // 0 = loop biasa; selain itu nomor exception yang terpotong
  uint32_t crumb;       // tahap (watchdog scratch[0])
};

// Aman terhadap micros() yang berputar balik tiap ~71,6 menit (pengurangan unsigned).
static inline bool hangStalled(uint32_t nowUs, uint32_t lastUs) { return (uint32_t)(nowUs - lastUs) >= HANG_STALL_US; }

static inline void hangLineAlive(char* out, size_t n, const HangRec& r) {
  snprintf(out, n, "Hang   : Core0 terakhir hidup pada detik ke-%lu", (unsigned long)(r.aliveMs / 1000UL));
}
static inline void hangLineSnap(char* out, size_t n, const HangRec& r) {
  if (r.snap != HANG_MAGIC) { snprintf(out, n, "Macet  : PC tidak tertangkap"); return; }
  snprintf(out, n, "Macet  : PC=0x%08lX LR=0x%08lX IRQ=%lu tahap=%lu %lums", (unsigned long)r.pc, (unsigned long)r.lr,
           (unsigned long)r.irq, (unsigned long)r.crumb, (unsigned long)r.stallMs);
}
