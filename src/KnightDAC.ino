// src/KnightDAC.ino
#include <Arduino.h>
#include <I2S.h>
#include <PWMAudio.h>
#include <hardware/pwm.h>
#include "led_logic.h"
#include "config.h"
#include "usb_audio_hid.h"
#include "dsp_audio.h"
#include "flash_storage.h"
#include "ui_display.h"
#include "kad_mon.h"
#include "perf_protect.h"
#include "clock_ctl.h"
#include "wdt_diag.h"
#include "hang_diag.h"
#include "drift_ctl.h"
#include "edge_diag.h"
#include "anti_click.h"
#include "rate_gate.h"
#include "serial_ctrl.h"

#ifndef PIN_PWM_AUDIO
#define PIN_PWM_AUDIO 18
#endif

// ============================================================================
// INSTANCE GLOBAL LINTAS-CORE
// ============================================================================
SharedAudioState  g_shared;
SystemConfig      g_sysCfg;
Diag              g_diag;
DapConfig         g_activeDap;
PresetSlot        g_presets[5];
DspPreparedParams g_dspStagingCopy;

AnaShared            g_anaShared;   // snapshot analyzer (seqlock, Core 1 -> Core 0)
AnaCtl               g_anaCtl;      // kontrol pengguna + governor (hanya Core 0)

AudioRingBuffer      g_audioRing;
Adafruit_USBD_UAC1   g_usbAudio;
Adafruit_USBD_WebUSB g_usbWeb;

static DisplayUi        g_ui;
static SerialController g_serialCtrl;
static DspEngine        g_dsp;
static DspEngine        g_dspProbe;   // hanya dipakai Core 1 saat DSP di-bypass: mengukur biaya DSP (output dibuang)
static PerfMeter        g_meter;
PerfProtect             g_perf;       // keputusan proteksi: hanya disentuh Core 0
EdgeLog                 g_edge;       // v0.7.1-dev: log diagnostik tepi stream (penulis: Core 1; pembaca: Core 0)

// Dua Driver Audio: I2S (PCM5102A: GP9/10/11) & PWM (Pico Bawaan: GP18/19)
static I2S      g_i2s(OUTPUT);
static PWMAudio g_pwm(PIN_PWM_AUDIO, true);

// v0.5.8: atomik (release/acquire) agar nilai yang ditulis Core 0 sebelum flag (g_bootKhz, g_ocDecision, konfigurasi
// clock awal) pasti terlihat oleh Core 1 setelah flag terbaca.
static std::atomic<bool> g_core0SetupDone{false};

// Tabel gelombang sinus 1 kHz murni @ 48 kHz di SRAM (48 sampel/siklus, level aman -12 dBFS)
__not_in_flash("kSine1kTable") static const int32_t kSine1kTable[48] = {
           0,   70075776,  138951552,  205450240,  268435456,  326825984,
   379619840,  425914368,  464927232,  496003072,  518619136,  532391936,
   536870912,  532391936,  518619136,  496003072,  464927232,  425914368,
   379619840,  326825984,  268435456,  205450240,  138951552,   70075776,
           0,  -70075776, -138951552, -205450240, -268435456, -326825984,
  -379619840, -425914368, -464927232, -496003072, -518619136, -532391936,
  -536870912, -532391936, -518619136, -496003072, -464927232, -425914368,
  -379619840, -326825984, -268435456, -205450240, -138951552,  -70075776
};

// ============================================================================
// CORE 0: SETUP & LOOP (USB AUDIO/WEBUSB/CDC, HITUNG DSP, OLED I2C, FLASH)
// ============================================================================
uint32_t g_bootKhz = (uint32_t)(F_CPU / 1000UL);
uint16_t g_bootMhz = (uint16_t)(F_CPU / 1000000UL);
uint8_t  g_ocDecision  = OC_DEC_NO_OPTIN;   // keputusan overclock saat boot (OcDecision)
bool     g_ocLatchedOff = false;

// Overclock saat boot (RP2040: 307,2 MHz = 12 MHz x 128 / 5). Flash dijalankan di clock/4 (boot2 /4).
// v0.5.8: OVERCLOCK BUKAN LAGI DEFAULT. Batas resmi RP2040 = 200 MHz; 240 MHz (clock build) dan 307,2 MHz keduanya
// di luar spesifikasi dan kestabilan 307,2 MHz tidak dapat dibuktikan tanpa uji hardware. Overclock hanya dijalankan
// bila SEMUA terpenuhi (ocDecide, clock_sync.h): build memintanya, pengguna menyetujui (OC ON, default OFF),
// bukan Mode Aman, dan TIDAK ADA reset watchdog baru-baru ini. Bila boot yang berjalan di overclock berakhir dengan
// reset watchdog/HardFault, persetujuan dicabut otomatis dan disimpan ke Flash (tidak mencoba lagi diam-diam).
// Watchdog sudah aktif dan Flash sudah dibaca sebelum fungsi ini, sehingga hang saat boot berujung reset.
static void applyBootOverclock() {
  g_ocDecision = g_ocLatchedOff ? (uint8_t)OC_DEC_NO_LATCHED
                                : ocDecide((uint32_t)KNIGHT_OVERCLOCK_KHZ, g_sysCfg.safeMode, g_wdtCount);
  // Tegangan harus sesuai clock yang SEDANG berjalan (raise-only; arduino-pico hanya menyetel 1,15 V untuk F_CPU > 133 MHz).
  clkEnsureVreg(clkNowKhz());
#if KNIGHT_OVERCLOCK_KHZ > 0
  if (g_ocDecision == OC_DEC_YES) {
    watchdog_hw->scratch[2] = OC_SCRATCH_MAGIC;      // SEBELUM clock berubah: hang apa pun sesudah ini dikaitkan ke OC
    clkEnsureVreg(KNIGHT_OVERCLOCK_KHZ);             // naikkan tegangan inti dulu (hanya bila register lebih rendah)
    if (set_sys_clock_khz(KNIGHT_OVERCLOCK_KHZ, false)) {
      g_bootKhz = KNIGHT_OVERCLOCK_KHZ;
    } else {
      watchdog_hw->scratch[2] = 0;                   // PLL menolak: tidak ada overclock, tidak ada atribusi
      g_ocDecision = OC_DEC_NO_PLL;
    }
  }
#endif
  // Clock sebenarnya dibaca dari konfigurasi clk_sys (tepat, mis. 307200 kHz). Penghitung frekuensi chip
  // (frequency_count_khz) hanya perkiraan kasar dan tidak dipakai untuk logika.
  g_bootKhz = clock_get_hz(clk_sys) / 1000UL;
  g_bootMhz = (uint16_t)((g_bootKhz + 500U) / 1000U);
}

void setup() {
  dbgBootCapture();
  hangBootCapture();
#if KNIGHT_WATCHDOG_MS > 0
  watchdog_enable(KNIGHT_WATCHDOG_MS, true);   // v0.5.7: aktif SEBELUM overclock; hang saat boot -> reset -> fallback
#endif
  loadAllFromFlash();                          // dibaca di clock build (240 MHz) agar safeMode bisa dipakai
  loadExtra(!(g_resetByWdt && g_wdtCount >= 2));   // reset beruntun: efek tidak dipulihkan
  autoPlayBoot();
  watchdog_update();
  // v0.5.8: boot sebelumnya berjalan di overclock lalu berakhir reset watchdog/HardFault -> cabut persetujuan OC
  // dan simpan (boot: belum ada streaming, aman menulis Flash). Mode Aman (bit0) tidak disentuh.
  if (ocShouldLatchOff(g_resetByWdt, g_prevBootOc) && bootModeOcOptIn(g_sysCfg.safeMode)) {
    g_sysCfg.safeMode = (uint8_t)(g_sysCfg.safeMode & ~BOOTMODE_OC_OPTIN);
    g_ocLatchedOff = true;
    saveAllToFlashNow();
    watchdog_update();
  }
  applyBootOverclock();
  watchdog_update();
  g_shared.clkActualKhz.store(g_bootKhz);
  g_shared.clkTargetKhz.store(g_bootKhz);
  clkCore0Publish(millis());                   // konfigurasi clock awal dari Flash -> Core 1 (satu word atomik)
  g_shared.dacOutputMode.store(g_sysCfg.dacOutputMode);
  watchdog_update();

  // Izinkan Core 1 langsung menginisialisasi mesin audio sebelum USB & logo boot berjalan
  g_core0SetupDone.store(true, std::memory_order_release);

  initUsbComposite(g_resetByWdt ? 1500 : 300);
  watchdog_update();
  g_serialCtrl.begin();
  g_ui.begin();                                // watchdog sudah aktif: boot & init OLED ikut dijaga
  gpio_set_function(LED_BUILTIN, GPIO_FUNC_PWM);
  pwm_set_enabled(pwm_gpio_to_slice_num(LED_BUILTIN), true);
  hangArm();
}

// Beban Core 0 (perkiraan): iterasi tercepat dianggap iterasi kosong
static void measureCore0() {
  static uint32_t last = 0, minCyc = 0xFFFFFFFFUL, n = 0, winMs = 0, winCyc = 0, winUs0 = 0;
  static uint64_t total = 0;
  const uint32_t c = rp2040.getCycleCount();
  const uint32_t d = c - last;
  last = c;
  if (d > 50U && d < minCyc) minCyc = d;
  total += d; n++;
  if ((uint32_t)(millis() - winMs) >= 500U) {
    const uint32_t el = millis() - winMs;
    winMs = millis();
    const uint32_t nowUs = micros();
    if (winUs0) g_diag.mhz0.store((c - winCyc) / ((nowUs - winUs0) ? (nowUs - winUs0) : 1U));
    winCyc = c; winUs0 = nowUs;
    g_diag.usbKBs.store(g_diag.rxBytes.exchange(0U) / (el ? el : 1U));
    const uint32_t lo = g_diag.lowOr.exchange(0U), sig = g_diag.sigOr.exchange(0U);
    if (lo) g_diag.srcBits.store(24U);
    else if (sig) g_diag.srcBits.store(16U);       // hening: pertahankan nilai lama
    uint64_t idle = (uint64_t)n * minCyc;
    g_diag.c0.store(idle >= total ? 0U : (uint32_t)(1000U - idle * 1000U / total));
    total = 0; n = 0;
  }
}

// Governor analyzer (Core 0): menurunkan frekuensi / mematikan analyzer bila beban DSP berisiko; hanya pengguna yang menyalakan lagi.
static void anaGovTick(uint32_t now) {
  if ((uint32_t)(now - g_anaCtl.lastEvalMs) >= ANA_GOV_PERIOD_MS) {
    g_anaCtl.lastEvalMs = now;
    // loadPermille hanya mengukur processFrame() (tanpa biaya analyzer); c1 = beban Core 1 TOTAL (1 - waktu tunggu buffer I2S)
    // sehingga biaya analyzer ikut terlihat. Pakai yang terbesar.
    const uint32_t c1 = g_diag.c1.load();
    const uint32_t load = g_perf.loadPermille > c1 ? g_perf.loadPermille : c1;
    anaGovEval(g_anaCtl, g_perf.loadValid, load, g_shared.perfLateFrames.load(), g_shared.perfUnderruns.load());
  }
  g_shared.anaLevel.store(g_anaCtl.level, std::memory_order_relaxed);
  g_shared.anaUnits.store(g_anaCtl.units, std::memory_order_relaxed);
  g_shared.anaEnabled.store(g_anaCtl.effective(), std::memory_order_relaxed);
}

// LED bawaan (GP25): denyut musik / kode kedip error (led_logic.h). PWM slice 4, terpisah dari PWM audio GP18/19.
static LedState g_led;
static void ledTick(uint32_t now) {
  static uint32_t last = 0;
  if ((uint32_t)(now - last) < 10U) return;
  last = now;
  uint8_t err = LED_OK;
  if (g_perf.state == PERF_STATE_ACTIVE) {
    if (g_perf.reason == PERF_REASON_UNDERRUN)      err = LED_ERR_UNDERRUN;
    else if (g_perf.reason == PERF_REASON_LATE)     err = LED_ERR_LATE;
    else if (g_perf.reason == PERF_REASON_RING)     err = LED_ERR_RING;
    else if (g_perf.reason == PERF_REASON_DSP_LOAD) err = LED_ERR_LOAD;
  }
  if (!err && g_kad.on && g_kad.fault)          err = LED_ERR_SENSOR;
  if (!err && g_resetByWdt && now < 30000U)     err = LED_ERR_RESET;
  if (!err && !g_diag.oledOk.load() && now < 30000U) err = LED_ERR_OLED;
  const uint32_t l = g_shared.vuLeftMilli.load(), r = g_shared.vuRightMilli.load();
  const bool playing = g_shared.streamActive.load() && !g_shared.hostMuted.load();
  const uint8_t v = g_led.step(now, err, playing, l > r ? l : r);
  pwm_set_gpio_level(LED_BUILTIN, (uint16_t)(v * v));   // koreksi gamma (0..65025)
}

void loop() {
  static uint32_t lastUiRefreshMs = 0;

  dbgWatchdogTick(millis());
  hangBeat(millis());
  clkCore0Publish(millis());   // v0.5.8: konfigurasi Auto Clock & gerbang stabilitas -> Core 1 (atomik, tanpa mutex)
  measureCore0();
  dbgCrumb(7);
  g_ui.service();
  ledTick(millis());

  // Prioritaskan pengurasan FIFO TinyUSB Audio di awal setiap siklus Core 0
  dbgCrumb(1);
  uac2DrainRxTask();
  usbStallRecover(millis());
  autoPlayTick(millis());
  bootselTick(millis());       // v0.8.5

  if (g_shared.recalcDspReq.exchange(false)) {
    publishDapConfigToCore1(g_activeDap, g_shared.sampleRateHz.load());
  }

  dbgCrumb(2);
  g_serialCtrl.poll(g_ui);
  uac2DrainRxTask();

  dbgCrumb(3);
  g_perf.update(millis());    // aritmetika integer ringan; tidak menyentuh I2C/layar
  anaGovTick(millis());

  dbgCrumb(4);
  g_ui.updatePowerState();
  dbgCrumb(5);
  processFlashAutoSave();
  uac2DrainRxTask();
  kadService();               // 0.8.1: langsung kembali bila deteksi OFF (bawaan)

  uint32_t now = millis();
  uint32_t curSr = g_shared.sampleRateHz.load();
  uint32_t uiInterval = g_ui.refreshIntervalMs(curSr);       // v0.7.0: ECO 250 / NORMAL 120 (150 @>=96 kHz) / FAST 80 (dibatasi @>=96 kHz)
  if ((now - lastUiRefreshMs) >= uiInterval) {
    lastUiRefreshMs = now;
    uac2DrainRxTask();
    dbgCrumb(6);
    g_ui.render();
    dbgCrumb(66);
    uac2DrainRxTask();
  }
}

// ============================================================================
// CORE 1: SETUP & LOOP AUDIO REAL-TIME (DUAL MODE: PCM I2S / PICO PWM + TES)
// ============================================================================
void setup1() {
  while (!g_core0SetupDone.load(std::memory_order_acquire)) {
    delay(1);
  }

  g_dsp.init(48000);
  g_dspProbe.init(48000);
  g_dspProbe.telemetryEnabled = false;   // probe tidak boleh menimpa VU / limiter GR
  g_shared.core1Ready.store(true);
}

static AnaState g_ana1;                 // milik Core 1
static bool     g_anaWasOn = false;

// Anti-klik (anti_click.h): fade, nada tes, dan dither anti auto-mute PCM5102A
static int32_t  s_outL = 0, s_outR = 0;   // sampel terakhir SEBELUM dither
static Playout  s_play;
static Dither   s_dither;
static RateGate s_rateGate;
static Fx5State s_gen;          // keadaan generator nada uji (GEN), terpisah dari DSP

static void __not_in_flash_func(emitFrame)(uint8_t mode, int32_t l, int32_t r) {
  s_outL = l;
  s_outR = r;
  static uint32_t waitUs = 0, winUs = 0, winCyc1 = 0;
  const uint32_t w0 = PERF_NOW_US();
  if (mode == DAC_OUT_PCM_I2S) {
    s_dither.apply(l, r);        // juga di Bit-Perfect; hanya mengubah sampel yang hening
    g_i2s.write(l);
    g_i2s.write(r);
  } else {
    g_pwm.write((int16_t)(l >> 16));
    g_pwm.write((int16_t)(r >> 16));
  }
  // Beban Core 1 = 1 - waktu menunggu buffer output
  const uint32_t w1 = PERF_NOW_US();
  if (w1 - w0 > 2U) waitUs += w1 - w0;
  if (w1 - winUs >= 500000U) {
    const uint32_t el = w1 - winUs;
    g_diag.c1.store(waitUs >= el ? 0U : 1000U - (uint32_t)((uint64_t)waitUs * 1000U / el));
    const uint32_t cy = rp2040.getCycleCount();
    if (winCyc1) g_diag.mhz1.store((cy - winCyc1) / el);
    winCyc1 = cy ? cy : 1U;
    winUs = w1; waitUs = 0;
  }
}

// v0.7.1-dev: DIAGNOSTIK tepi stream. Hanya MENYALIN penghitung ke g_edge; tidak memengaruhi sampel/DSP/ring.
static uint32_t s_rateChg = 0;   // Core 1: berapa kali sample-rate/clock/mode output diganti sejak boot

static void __not_in_flash_func(edgeDiagStep)(bool sa, bool changed, uint32_t sr) {
  EdgeSnap s;
  s.nowMs     = millis();
  s.outL      = s_outL;
  s.outR      = s_outR;
  s.und       = g_shared.perfUnderruns.load(std::memory_order_relaxed);
  s.c1        = g_diag.c1.load(std::memory_order_relaxed);
  s.ringRaw   = g_audioRing.writeIdx.load(std::memory_order_relaxed) - g_audioRing.readIdx.load(std::memory_order_relaxed);
  s.ringAvail = g_audioRing.available();
  s.flush     = g_diag.oledFlush.load(std::memory_order_relaxed);
  s.i2c       = g_diag.i2cTx.load(std::memory_order_relaxed);
  s.rateChg   = s_rateChg;
  s.sr        = sr;
  s.txBusy    = g_diag.oledTxBusy.load(std::memory_order_relaxed);
  s.frozen    = g_diag.oledFrozen.load(std::memory_order_relaxed);
  s.dspMode   = (uint8_t)((g_dsp.p.cfg.bitPerfectBypass ? 1U : 0U) | (g_dsp.protW >= 65536 ? 2U : 0U) | (g_dsp.p.cfg.softFadeEnabled ? 4U : 0U));
  if (changed) g_edge.onEdge(sa, s); else g_edge.tick(s);
}

void __not_in_flash_func(loop1)() {
  static uint16_t beatTick = 0;
  if ((++beatTick & 0x3FFU) == 0) g_shared.core1Beat.store(g_shared.core1Beat.load(std::memory_order_relaxed) + 1U, std::memory_order_relaxed);

  static uint8_t  activeMode     = 255;
  static uint32_t activeSr       = 48000;
  static uint32_t faderSr        = 0;
  static uint16_t toneVuCnt      = 0;
  static uint16_t probeTick      = 0;
  static uint16_t ringTick       = 0;
  static uint32_t ringMax        = 0;
  static bool     protBypassPub  = false;

  const bool     testReq = g_shared.pcmTestTone.load();
  const uint32_t genReq  = g_fx5Gen;
  const uint32_t toneReq = testReq ? 1U : (genReq != GEN_OFF ? 1U + genReq : 0U);   // TEST diutamakan
  const bool toneMode    = s_play.updateTone(toneReq);
  uint8_t    desiredMode = g_shared.dacOutputMode.load();
  const uint32_t hostSr  = s_rateGate.update(g_shared.sampleRateHz.load(), millis());   // stabil 200 ms
  uint32_t   desiredSr   = toneMode ? 48000U : hostSr;

  // Auto Clock (v0.4.5): dicek saat rate berganti dan tiap 256 frame; clock hanya diganti pada saat aman
  static uint8_t clkTick = 0;
  const bool rateChanging = (activeMode != 255 && desiredMode == activeMode && desiredSr != activeSr);
  bool clkChanged = false;
  if (rateChanging || (++clkTick == 0)) {
    clkChanged = clkCore1Sync(desiredSr, rateChanging || (s_play.music.silent() && (!g_shared.streamActive.load() || !s_play.primed)), millis());
  }

  if (desiredMode == activeMode && desiredSr != activeSr) {
    // Ganti sample rate tanpa mematikan output (mencegah jedug)
    if (activeMode == DAC_OUT_PCM_I2S) g_i2s.setFrequency(desiredSr);
    else g_pwm.setFrequency(desiredSr);
    s_rateChg++;
    activeSr     = desiredSr;
    s_play.primed = false;
  } else if (clkChanged && desiredMode == activeMode && activeMode != 255) {
    // Clock berubah: hitung ulang pembagi clock output untuk sample rate yang sama
    if (activeMode == DAC_OUT_PCM_I2S) g_i2s.setFrequency(activeSr);
    else g_pwm.setFrequency(activeSr);
    s_rateChg++;
    s_play.primed = false;
  }

  if (desiredMode != activeMode) {
    if (activeMode == DAC_OUT_PCM_I2S) {
      g_i2s.end();
    } else if (activeMode == DAC_OUT_PICO_PWM) {
      g_pwm.end();
    }

    if (desiredMode == DAC_OUT_PCM_I2S) {
      g_i2s.setDATA(PIN_I2S_DIN);
      g_i2s.setBCLK(PIN_I2S_BCK);
      g_i2s.setBitsPerSample(32);
      g_i2s.setBuffers(8, 256, AC_LSB24);   // underflow DMA pun tidak mengirim nol digital
      g_i2s.begin(desiredSr);
    } else {
      g_pwm.setBuffers(8, 256);
      g_pwm.begin(desiredSr);
    }

    activeMode     = desiredMode;
    activeSr       = desiredSr;
    s_play.primed  = false;
    s_play.driftGuard = 0;
    s_rateChg++;
  }

  if (faderSr != activeSr) { faderSr = activeSr; s_play.setRate(activeSr); }

  const uint8_t mode = activeMode;
  auto emit = [mode](int32_t l, int32_t r) __attribute__((always_inline)) { emitFrame(mode, l, r); };

  // Nada uji (TEST 1 kHz atau GEN): jalan tanpa musik, tidak lewat DSP, selalu 48 kHz, dengan fade-in/out
  if (toneMode) {
    static uint32_t lastSrc = 0;
    static int32_t  genPkL = 0, genPkR = 0;
    const uint32_t src = s_play.toneSrc;
    if (src != lastSrc) { lastSrc = src; s_gen.genLast = GEN_OFF; }   // GEN mulai dari awal (60 detik)
    s_play.drain(g_audioRing);                                        // audio HP dibuang selama nada

    const bool flash = g_shared.flashSyncMute.load();                 // Flash akan ditulis: senyapkan dulu
    const bool up    = (toneReq == src) && !flash;
    if (src == 1U) {
      s_play.toneFrame(up, kSine1kTable, 48U, emit);
    } else {
      int32_t l = 0, r = 0;
      s_gen.generate(src - 1U, l, r);
      l = fx5Clamp(l); r = fx5Clamp(r);
      if (l > genPkL) genPkL = l;
      if (r > genPkR) genPkR = r;
      s_play.toneSample(up, (int32_t)((uint32_t)l << 4), (int32_t)((uint32_t)r << 4), emit);
    }
    if (flash && s_play.tone.silent()) g_shared.flashMuteAck.store(true);

    if ((++toneVuCnt & 0x1FFU) == 0) {
      g_shared.vuLeftMilli.store(src == 1U ? 250U : (uint32_t)(((uint64_t)genPkL * 1000U) >> 27));
      g_shared.vuRightMilli.store(src == 1U ? 250U : (uint32_t)(((uint64_t)genPkR * 1000U) >> 27));
      genPkL = genPkR = 0;
    }
    return;
  }

  g_dsp.syncParameters(activeSr);
  const bool probeWanted = g_shared.probeWanted.load(std::memory_order_relaxed);
  if (probeWanted) g_dspProbe.syncParameters(activeSr);
  g_dsp.setProtectionBypass(g_shared.protBypass.load(std::memory_order_relaxed));

  const bool streamNow = g_shared.streamActive.load();
  bool targetPlay = streamNow && !g_shared.hostMuted.load() &&
                    !g_shared.flashSyncMute.load() && !toneReq &&
                    !s_rateGate.pending();

  // v0.7.1-dev: diagnostik tepi stream (hanya baca/salin). Jendela pasca-edge dicicil tiap 16 pemanggilan.
  {
    static bool     prevStream = false;
    static uint8_t  edgeDiv    = 0;
    if (streamNow != prevStream) {
      prevStream = streamNow;
      edgeDiagStep(streamNow, true, activeSr);
    } else if (g_edge.pending && ((++edgeDiv & 15U) == 0U)) {
      edgeDiagStep(streamNow, false, activeSr);
    }
  }

  if (!targetPlay && g_ana1.acc.frames) anaReset(g_ana1);   // jendela analyzer tidak melintasi jeda/hening

  // Pantau okupansi ring (sampel tiap 16 frame, terbit tiap 1024 frame) -> indikator konsumen terlalu lambat
  if (s_play.primed && (++ringTick & 15U) == 0) {
    uint32_t a = g_audioRing.available();
    if (a > ringMax) ringMax = a;
    if ((ringTick & 1023U) == 0) {
      g_meter.publishRing(ringMax);
      ringMax = 0;
    }
  }

  auto dsp = [&](const StereoSample24& sample, int32_t& outL, int32_t& outR) __attribute__((always_inline)) {
    // ---- Analyzer (Fase 4): hanya MEMBACA sampel yang sudah di-pop; statistik integer; tanpa alokasi/blocking ----
    if (g_shared.anaEnabled.load(std::memory_order_relaxed)) {
      anaFrame(g_ana1, sample.l, sample.r, activeSr, g_shared.anaLevel.load(std::memory_order_relaxed),
               g_shared.anaUnits.load(std::memory_order_relaxed), g_anaShared);
      g_anaWasOn = true;
    } else if (g_anaWasOn) {
      anaReset(g_ana1);
      g_anaWasOn = false;
    }

    // ---- Jalur DSP (diukur): waktu proses processFrame() vs durasi satu frame audio ----
    const uint32_t t0 = PERF_NOW_US();
    g_dsp.processFrame(sample.l, sample.r, true, outL, outR);
    const uint32_t dt = PERF_NOW_US() - t0;

    if (g_dsp.isDspRunning()) {
      g_meter.add(dt, activeSr, false);
    } else if (probeWanted && !g_dsp.p.cfg.bitPerfectBypass && ((++probeTick) & (PERF_PROBE_DIVIDER - 1U)) == 0) {
      // DSP sedang di-bypass oleh proteksi: ukur biaya DSP pada 1 dari 16 frame (output dibuang)
      int32_t pl, pr;
      const uint32_t p0 = PERF_NOW_US();
      g_dspProbe.processFrame(sample.l, sample.r, true, pl, pr);
      g_meter.add(PERF_NOW_US() - p0, activeSr, true);
    }
  };

  const int8_t   prevDrift   = s_play.driftMode;
  const uint32_t prevUnder   = s_play.underruns;
  const uint32_t prevMerges  = s_play.merges;
  const uint32_t prevInserts = s_play.inserts;

  s_play.musicFrame(g_audioRing, targetPlay, dsp, emit);

  if (s_play.driftMode != prevDrift) g_shared.driftState.store(s_play.driftMode > 0 ? 1 : (s_play.driftMode < 0 ? 2 : 0), std::memory_order_relaxed);
  if (s_play.underruns != prevUnder) g_shared.perfUnderruns.store(g_shared.perfUnderruns.load(std::memory_order_relaxed) + 1U, std::memory_order_relaxed);
  if (s_play.merges != prevMerges) g_shared.driftMerges.store(g_shared.driftMerges.load(std::memory_order_relaxed) + 1U, std::memory_order_relaxed);
  if (s_play.inserts != prevInserts) g_shared.driftInserts.store(g_shared.driftInserts.load(std::memory_order_relaxed) + 1U, std::memory_order_relaxed);

  const bool bypPub = (g_dsp.protW >= 65536);
  if (bypPub != protBypassPub) {
    protBypassPub = bypPub;
    g_shared.dspBypassActive.store(bypPub);
  }

  if (!s_play.primed && s_play.music.silent()) {
    g_dsp.goIdle();
    // Handshake Flash: konfirmasi ke Core 0 hanya setelah fade-out selesai
    if (g_shared.flashSyncMute.load()) g_shared.flashMuteAck.store(true);
  }
}
