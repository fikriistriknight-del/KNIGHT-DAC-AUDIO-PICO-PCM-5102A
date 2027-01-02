#pragma once
#include <stdint.h>
// Logika ekspresi maskot (murni, bisa dites di PC).
// Panik HANYA bila status proteksi WARN/ACTIVE. Semangat & panik tidak menambah hitungan di jalur audio: hanya VU yang sudah ada.
enum { MK_NORMAL = 0, MK_KEDIP, MK_PANIK1, MK_PANIK2, MK_NGANTUK, MK_TIDUR1, MK_TIDUR2, MK_SEMANGAT1, MK_SEMANGAT2,
       MK_BINGUNG1, MK_BINGUNG2, MK_CARI1, MK_CARI2, MK_AKSI1, MK_AKSI2, MK_SIAGA1, MK_SIAGA2,
       MK_SENANG, MK_LOVE, MK_WINK, MK_KAGET, MK_SEDIH, MK_SSST, MK_MUSIK1, MK_MUSIK2, MK_LAPAR, MK_KEREN, MK_PESTA,
       MK_PUSING, MK_TERBALIK, MK_REBAHAN, MK_DICAS, MK_KEPANASAN, MK_KEDINGINAN, MK_PAGI, MK_MALAM, MK_DADAH, MK_GELI, MK_MALU, MK_MARAH, MK_NGAMBEK, MK_BANGGA, MK_TERHARU, MK_CURIGA, MK_NGAKAK, MK_MAKAN, MK_NGETEH, MK_MIKIR, MK_COUNT };
struct MaskotState {
  uint32_t quietAt = 0, panicUntil = 0, hypeUntil = 0, hiUntil = 0;
  bool quiet = false;
  // hiRes : musik 96 kHz jalan (stream aktif, tidak mute, bukan nada tes)
  // hiSound : ada suara (VU sudah dikompensasi volume HP), atau volume terlalu kecil untuk dinilai
  uint8_t step(uint32_t now, bool playing, uint32_t vu, bool warn, bool hiRes = false, bool hiSound = false,
               bool light = false, bool bingung = false, bool aksi = false) {
    // Semangat 96 kHz: ditahan 3 dtk melewati jeda pendek; langsung lepas saat stop/mute/ganti rate.
    if (!hiRes) hiUntil = 0;
    else if (hiSound) hiUntil = (now + 3000U) | 1U;
    if (hiUntil && (int32_t)(hiUntil - now) <= 0) hiUntil = 0;
    const bool q = !hiUntil && (!playing || vu < 5U);
    if (q && !quiet) quietAt = now;
    quiet = q;
    if (warn) panicUntil = (now + 2000U) | 1U;            // ditahan 2 detik agar terbaca
    if (panicUntil && (int32_t)(panicUntil - now) <= 0) panicUntil = 0;
    if (panicUntil) return (uint8_t)(MK_PANIK1 + ((now / 300U) & 1U));
    const uint8_t fr = (uint8_t)((now / 500U) & 1U);
    if (aksi) return (uint8_t)(MK_AKSI1 + fr);           // baru menekan Play
    if (bingung) return (uint8_t)(MK_BINGUNG1 + fr);     // baru bangun dari reset
    if (light) return (uint8_t)(MK_SIAGA1 + fr);         // proteksi ringan
    if (hiUntil) { hypeUntil = 0; return (uint8_t)(MK_SEMANGAT1 + ((now / 300U) & 1U)); }
    // Semangat: VU kencang (>= 600 permil); ditahan 1,5 dtk agar tidak berkedip-kedip. Panik tetap diutamakan.
    if (q) hypeUntil = 0;
    else if (vu >= 600U) hypeUntil = (now + 1500U) | 1U;
    if (hypeUntil && (int32_t)(hypeUntil - now) <= 0) hypeUntil = 0;
    if (hypeUntil) return (uint8_t)(MK_SEMANGAT1 + ((now / 300U) & 1U));
    if (q) {
      const uint32_t t = now - quietAt;
      if (t >= 25000U) return (uint8_t)(MK_TIDUR1 + ((now / 1000U) & 1U));
      if (t >= 8000U) return MK_NGANTUK;
      if (playing && !hiSound && t >= 5000U) return (uint8_t)(MK_CARI1 + fr);   // stream jalan tapi hening
    }
    return (now % 4000U) < 200U ? MK_KEDIP : MK_NORMAL;
  }
};

// 0.9.1: ekspresi tambahan. Menimpa hasil MaskotState; panik, aksi, bingung, dan siaga tetap diutamakan.
struct MaskotExtra {
  uint32_t playAt = 0, mutedAt = 0, kagetUntil = 0, pestaUntil = 0;
  uint8_t  lastVol = 255;
  bool     wasPlaying = false, wasMuted = false, wasVideo = false;
  uint8_t step(uint32_t now, uint8_t base, bool playing, bool muted, uint8_t volPct, uint32_t vu,
               bool fault, bool lowBatt, bool bitPerfect, bool video) {
    if (playing && !wasPlaying) playAt = now;
    if (muted && !wasMuted) mutedAt = now;
    if (lastVol != 255 && volPct >= lastVol + 20) kagetUntil = (now + 2000U) | 1U;
    if (wasVideo && !video) pestaUntil = (now + 6000U) | 1U;
    wasPlaying = playing; wasMuted = muted; wasVideo = video; lastVol = volPct;
    if (kagetUntil && (int32_t)(kagetUntil - now) <= 0) kagetUntil = 0;
    if (pestaUntil && (int32_t)(pestaUntil - now) <= 0) pestaUntil = 0;

    if (base == MK_PANIK1 || base == MK_PANIK2 || (base >= MK_BINGUNG1 && base <= MK_SIAGA2 && base != MK_CARI1 && base != MK_CARI2)) return base;
    if (pestaUntil) return MK_PESTA;
    if (fault) return MK_SEDIH;
    if (kagetUntil) return MK_KAGET;
    if (muted && now - mutedAt < 6000U) return MK_SSST;
    if (lowBatt && (now % 20000U) < 4000U) return MK_LAPAR;
    if (playing && now - playAt < 3000U) return MK_SENANG;
    if (playing && vu >= 5U) {
      const uint32_t t = now - playAt, slot = t % 60000U;
      if (t >= 600000U && slot < 5000U) return MK_LOVE;                      // sudah 10 menit menemani
      if (bitPerfect && slot >= 20000U && slot < 25000U) return MK_KEREN;
      if (slot >= 40000U && slot < 48000U) return (uint8_t)(MK_MUSIK1 + ((now / 400U) & 1U));
    }
    if (base == MK_KEDIP && ((now / 4000U) % 3U) == 2U) return MK_WINK;
    return base;
  }
};
