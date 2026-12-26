// src/kad_mon.h (0.8.1) — Audio Detection BACA SAJA (Core 0). GP26 = kiri, GP27 = kanan.
// Tidak mengubah gain atau jalur audio. Bawaan OFF: ADC/DMA baru disentuh setelah "KAD ON".
#pragma once
#include <Arduino.h>
#include <hardware/adc.h>
#include <hardware/dma.h>
#include "kad_view.h"
#define KAD_PAIRS 512U                      // 24 kHz per kanal, ~21 ms
static uint16_t s_kadBuf[KAD_PAIRS * 2];
static int      s_kadDma = -1;
static bool     s_kadBusy = false;

static void kadAbort() {
  if (!s_kadBusy) return;
  adc_run(false);
  dma_channel_abort(s_kadDma);
  adc_set_round_robin(0);
  while (!(adc_hw->cs & ADC_CS_READY_BITS)) {}
  adc_fifo_drain();
  s_kadBusy = false;
}

static bool kadSetOn(bool on) {
  if (on && s_kadDma < 0) {
    s_kadDma = dma_claim_unused_channel(false);
    if (s_kadDma < 0) return false;
    adc_init(); adc_gpio_init(26); adc_gpio_init(27);
    g_kadAbortHook = kadAbort;
  }
  if (!on) { kadAbort(); s_kadRxMv[0] = s_kadRxMv[1] = 0; g_scopeOn = false; }
  if (on != g_kad.on) g_kad.reset();
  g_kad.on = on;
  if (!on) g_kad.hw = false;
  g_kad.rules = KAD_SILENT | KAD_CLIP | KAD_NOISE;   // timpang/tertukar butuh RMS dari jalur audio: tidak dipakai
  return true;
}

// Osiloskop menumpang tangkapan KAD; hanya bisa ON kalau KAD ON.
static bool scopeSetOn(bool on) {
  if (on && !g_kad.on) return false;
  if (on != g_scopeOn) { memset(g_scopeL, 0, sizeof g_scopeL); memset(g_scopeR, 0, sizeof g_scopeR); }
  g_scopeOn = on;
  return true;
}

static void kadStartCapture() {
  dma_channel_config c = dma_channel_get_default_config(s_kadDma);
  channel_config_set_transfer_data_size(&c, DMA_SIZE_16);
  channel_config_set_read_increment(&c, false);
  channel_config_set_write_increment(&c, true);
  channel_config_set_dreq(&c, DREQ_ADC);
  adc_fifo_setup(true, true, 1, false, false);       // diulang tiap kali: adc_init() lain bisa menghapusnya
  adc_set_clkdiv(999.0f);                            // 48 ksps total
  adc_fifo_drain();
  adc_select_input(0);
  adc_set_round_robin(0x3);
  dma_channel_configure(s_kadDma, &c, s_kadBuf, &adc_hw->fifo, KAD_PAIRS * 2, true);
  adc_run(true);
  s_kadBusy = true;
}

static void kadService() {
  if (!g_kad.on) return;
  static uint32_t lastMs = 0;
  if (!s_kadBusy) {
    if (millis() - lastMs < 50U) return;
    lastMs = millis();
    kadStartCapture();
    return;
  }
  if (dma_channel_is_busy(s_kadDma)) return;
  kadAbort();
  if (g_scopeOn) kadScopeExtract(s_kadBuf, KAD_PAIRS, g_scopeL, g_scopeR);

  KadIn in = {};
  float* mean[2] = { &in.meanL, &in.meanR }; float* rms[2] = { &in.rxL, &in.rxR };
  float* flat[2] = { &in.flatL, &in.flatR }; float* pk[2] = { &in.pkL, &in.pkR };
  for (int c = 0; c < 2; c++) {
    uint32_t sum = 0;
    for (uint32_t i = 0; i < KAD_PAIRS; i++) {
      const uint16_t v = s_kadBuf[i * 2 + c];
      sum += v;
      if (v <= 40 || v >= 4055) in.rail++;
    }
    const int32_t m = (int32_t)(sum / KAD_PAIRS);
    uint32_t sq = 0; int32_t top = 0;
    for (uint32_t i = 0; i < KAD_PAIRS; i++) {
      const int32_t d = (int32_t)s_kadBuf[i * 2 + c] - m, a = d < 0 ? -d : d;
      sq += (uint32_t)(d * d) >> 4;
      if (a > top) top = a;
    }
    uint32_t near = 0;
    for (uint32_t i = 0; i < KAD_PAIRS; i++) {
      const int32_t d = (int32_t)s_kadBuf[i * 2 + c] - m;
      if ((d < 0 ? -d : d) * 50 >= top * 49) near++;
    }
    *mean[c] = (float)m; *rms[c] = sqrtf((float)sq * 16.0f / KAD_PAIRS);
    *flat[c] = (float)near / KAD_PAIRS; *pk[c] = (float)top;
    s_kadRxMv[c] = *rms[c] * 3300.0f / 4095.0f;
  }
  // Level yang dikirim diperkirakan dari VU yang sudah ada (hanya dibaca).
  const bool play = g_shared.streamActive.load() && !g_shared.hostMuted.load();
  in.txL = play ? g_shared.vuLeftMilli.load() / 1000.0f : 0.0f;
  in.txR = play ? g_shared.vuRightMilli.load() / 1000.0f : 0.0f;
  g_kad.step(millis(), in);
}
