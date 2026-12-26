// src/anti_click.h
// Anti-klik untuk jalur keluaran audio (Core 1). MURNI (tanpa Arduino/Pico SDK) agar logika yang SAMA diuji di host.
//   Fader   : fade-in/out 8 ms (kurva S). Posisi penuh = sampel diteruskan apa adanya (Bit-Perfect tetap identik).
//   Dither  : mencegah auto-mute PCM5102A (aktif bila L dan R nol digital 1024 sampel berturut-turut).
//   Playout : kapan mengambil sampel dari ring, kapan fade, kapan sisa buffer dibuang, nada tes.
#pragma once
#include <stdint.h>
#include "audio_ring.h"
#include "drift_ctl.h"

#define AC_FADE_MS       8U       // lama fade-in / fade-out
#define AC_LSB24         256      // 1 LSB 24-bit pada skala 32-bit I2S
#define AC_QUIET_FRAMES  256U     // setelah sekian frame hening, dither menyala (jauh di bawah 1024)

#define AC_INLINE inline __attribute__((always_inline))   // menyatu ke loop1() yang berjalan di SRAM

struct Fader {
  uint32_t pos    = 0;            // 0 (senyap) .. 65536 (penuh)
  uint32_t step   = 171;
  uint32_t frames = 384;          // panjang fade dalam frame

  AC_INLINE void setRate(uint32_t sr) {
    frames = (sr * AC_FADE_MS) / 1000U;
    if (frames < 1U) frames = 1U;
    step = (65536U + frames - 1U) / frames;
  }
  AC_INLINE void up()   { pos = (pos + step >= 65536U) ? 65536U : pos + step; }
  AC_INLINE void down() { pos = (pos <= step) ? 0U : pos - step; }
  AC_INLINE bool silent() const { return pos == 0U; }
  AC_INLINE int32_t apply(int32_t x) const {
    if (pos >= 65536U) return x;
    const uint32_t t2 = (uint32_t)(((uint64_t)pos * pos) >> 16);
    const uint32_t g  = (uint32_t)(((uint64_t)t2 * (196608U - 2U * pos)) >> 16);   // 3t^2 - 2t^3
    return (int32_t)(((int64_t)x * (int32_t)g) >> 16);
  }
};

struct Dither {
  uint32_t quiet = 0;
  bool     neg   = false;
  // Hening = |sampel| di bawah 1 LSB 24-bit pada KEDUA kanal. Selain itu sampel tidak disentuh.
  AC_INLINE void apply(int32_t& l, int32_t& r) {
    if (l > -AC_LSB24 && l < AC_LSB24 && r > -AC_LSB24 && r < AC_LSB24) {
      if (quiet < AC_QUIET_FRAMES) { quiet++; return; }
      l = r = neg ? -AC_LSB24 : AC_LSB24;
      neg = !neg;
    } else {
      quiet = 0;
    }
  }
};

struct Playout {
  Fader    music, tone;
  bool     primed    = false;
  bool     hadData   = false;
  bool     toneMode  = false;
  int8_t   driftMode = 0;          // 0 diam, +1 gabung, -1 sisip
  uint16_t driftGuard = 0;
  uint8_t  toneIdx   = 0;
  uint32_t toneSrc   = 0;          // sumber nada: 0 tidak ada, 1 TEST 1 kHz, >=2 generator
  int32_t  heldL = 0, heldR = 0;   // keluaran DSP terakhir sebelum fade
  int32_t  lastL = 0, lastR = 0;   // keluaran terakhir yang dipancarkan
  uint32_t underruns = 0, merges = 0, inserts = 0;

  AC_INLINE void setRate(uint32_t sr) { music.setRate(sr); tone.setRate(sr); }

  // Nada baru mulai setelah musik senyap, dan baru selesai/berganti setelah nada senyap.
  // Ganti sumber (TEST <-> GEN) tetap di mode nada, jadi sample rate tidak bolak-balik.
  AC_INLINE bool updateTone(uint32_t want) {
    if (!toneMode) {
      if (want && music.silent()) { toneMode = true; toneSrc = want; toneIdx = 0; }
    } else if (want != toneSrc && tone.silent()) {
      if (want) { toneSrc = want; toneIdx = 0; }
      else      { toneMode = false; toneSrc = 0; primed = false; }
    }
    return toneMode;
  }

  // Selama nada: buang audio dari HP supaya tidak ada sisa lama saat musik kembali
  AC_INLINE void drain(AudioRingBuffer& ring) {
    StereoSample24 s;
    ring.applyFlush();
    while (ring.pop(s)) {}
    primed = false;
    hadData = false;
    driftMode = 0;
  }

  // Sampel nada dari luar (generator), dengan fade yang sama
  template <class Emit>
  AC_INLINE void toneSample(bool up, int32_t l, int32_t r, Emit emit) {
    if (up) tone.up(); else tone.down();
    out(tone.apply(l), tone.apply(r), emit);
  }

  template <class Emit>
  AC_INLINE void out(int32_t l, int32_t r, Emit& emit) { lastL = l; lastR = r; emit(l, r); }

  template <class Emit>
  AC_INLINE void toneFrame(bool testReq, const int32_t* table, uint8_t len, Emit emit) {
    if (testReq) tone.up(); else tone.down();
    const int32_t s = tone.apply(table[toneIdx]);
    toneIdx = (uint8_t)((toneIdx + 1U) % len);
    out(s, s, emit);
  }

  // Tidak ada sampel baru: tahan nilai terakhir sambil diturunkan sampai nol
  template <class Emit>
  AC_INLINE void fadeHeld(Emit& emit) {
    music.down();
    out(music.apply(heldL), music.apply(heldR), emit);
  }

  AC_INLINE void noteUnderrun() {
    if (hadData) { hadData = false; underruns++; }
  }

  // proc(StereoSample24, int32_t& outL, int32_t& outR) = DSP;  emit(l, r) = kirim satu frame
  template <class Proc, class Emit>
  AC_INLINE void musicFrame(AudioRingBuffer& ring, bool play, Proc proc, Emit emit) {
    StereoSample24 s;
    int32_t l = 0, r = 0;

    if (!play) {                                   // stop / pause / mute / tulis Flash / nada tes
      hadData = false;
      if (primed && !music.silent() && !ring.flushPending.load() && ring.pop(s)) {
        music.down();                              // fade-out memakai sisa buffer
        proc(s, l, r);
        heldL = l; heldR = r;
        out(music.apply(l), music.apply(r), emit);
        return;
      }
      primed = false;
      driftMode = 0;
      if (!music.silent()) { fadeHeld(emit); return; }
      while (ring.pop(s)) {}                       // sisa buffer dibuang SETELAH senyap
      out(0, 0, emit);
      return;
    }

    if (primed && ring.flushPending.load()) primed = false;   // clear() dari USB saat masih bunyi
    if (!primed) {
      ring.applyFlush();
      if (!music.silent()) { fadeHeld(emit); return; }
      if (ring.available() < DRIFT_TARGET_FRAMES) { out(0, 0, emit); return; }   // isi ulang ~50 %
      primed = true;
      driftMode = 0;
    }

    const uint32_t avail = ring.available();
    driftMode = driftNextMode(driftMode, avail);
    const bool driftTick = (driftMode != 0) && ((++driftGuard & 0xFFU) == 0);

    if (!ring.pop(s)) {
      noteUnderrun();
      primed = false;
      fadeHeld(emit);
      return;
    }
    hadData = true;

    if (driftTick && driftMode > 0) {
      merges++;
      StereoSample24 nxt;
      if (ring.pop(nxt)) {
        s.l = (int32_t)(((int64_t)s.l + nxt.l) >> 1);
        s.r = (int32_t)(((int64_t)s.r + nxt.r) >> 1);
      }
    }

    if (avail <= music.frames) music.down();       // buffer hampir habis
    else music.up();

    proc(s, l, r);
    heldL = l; heldR = r;
    l = music.apply(l);
    r = music.apply(r);
    if (driftTick && driftMode < 0) {
      inserts++;
      out((int32_t)(((int64_t)lastL + l) >> 1), (int32_t)(((int64_t)lastR + r) >> 1), emit);
    }
    out(l, r, emit);

    if (music.silent() && avail <= music.frames) { // sudah senyap karena buffer tipis: isi ulang
      noteUnderrun();
      primed = false;
    }
  }
};
