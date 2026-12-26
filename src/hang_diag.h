// src/hang_diag.h — saat Core 0 macet > 3 s, interrupt timer memotret alamat kode yang sedang berjalan.
// Hanya mencatat: tidak memperbaiki apa pun, tidak menyentuh audio/USB. Core 1 tidak terlibat.
// Batas: bila interrupt Core 0 dimatikan saat macet, potret tidak bisa diambil (itu pun petunjuk).
#pragma once
#include <Arduino.h>
#include <hardware/timer.h>
#include <hardware/irq.h>
#include <hardware/watchdog.h>
#include "hang_logic.h"
#include "wdt_diag.h"

static HangRec __uninitialized_ram(s_hangRec);   // selamat dari reset watchdog
static HangRec g_hang = {};                      // salinan untuk boot ini
static bool    g_hangValid = false;
static volatile uint32_t s_hangBeatUs = 0;
static int     s_hangAlarm = -1;

// Panggil sekali di awal setup(), sesudah dbgBootCapture().
static inline void hangBootCapture() {
  if (g_resetByWdt && s_hangRec.magic == HANG_MAGIC) {
    g_hang = s_hangRec;
    g_hangValid = true;
    if (!g_crash.fault && g_hang.snap == HANG_MAGIC) g_crash.pc = g_hang.pc;   // tampil di layar reset
  }
  s_hangRec.magic = 0;
  s_hangRec.snap = 0;
}

extern "C" void __attribute__((used)) __not_in_flash_func(knightHangSnap)(const uint32_t* sp) {
  timer_hw->intr = 1u << s_hangAlarm;
  timer_hw->alarm[s_hangAlarm] = timer_hw->timerawl + HANG_TICK_US;
  const uint32_t now = timer_hw->timerawl;
  if (!hangStalled(now, s_hangBeatUs)) return;
  s_hangRec.lr      = sp[5];
  s_hangRec.pc      = sp[6];
  s_hangRec.irq     = sp[7] & 0x3Fu;
  s_hangRec.crumb   = watchdog_hw->scratch[0];
  s_hangRec.stallMs = (now - s_hangBeatUs) / 1000u;
  s_hangRec.snap    = HANG_MAGIC;
}
static void __attribute__((naked, section(".time_critical.knight_hang_isr"))) knightHangIsr() {
  __asm volatile("mrs r0, msp\n ldr r1, =knightHangSnap\n bx r1\n");
}

// Panggil tiap putaran loop() Core 0.
static inline void hangBeat(uint32_t nowMs) {
  s_hangBeatUs = timer_hw->timerawl;
  s_hangRec.aliveMs = nowMs;
  s_hangRec.snap = 0;          // loop jalan lagi: potret lama (macet sementara) dibatalkan
  s_hangRec.magic = HANG_MAGIC;
}

// Panggil di akhir setup() (logo boot boleh lama, jadi tidak ikut diawasi).
static inline void hangArm() {
  s_hangAlarm = hardware_alarm_claim_unused(false);
  if (s_hangAlarm < 0) return;
  hangBeat(millis());
  const uint irq = TIMER_IRQ_0 + (uint)s_hangAlarm;
  irq_set_exclusive_handler(irq, knightHangIsr);
  irq_set_priority(irq, 0);
  hw_set_bits(&timer_hw->inte, 1u << s_hangAlarm);
  irq_set_enabled(irq, true);
  timer_hw->alarm[s_hangAlarm] = timer_hw->timerawl + HANG_TICK_US;
}
