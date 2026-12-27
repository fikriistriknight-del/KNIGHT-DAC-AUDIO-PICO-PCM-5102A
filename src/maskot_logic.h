#pragma once
#include <stdint.h>
// Logika ekspresi maskot (murni, bisa dites di PC).
// Panik HANYA bila status proteksi WARN/ACTIVE. Semangat & panik tidak menambah hitungan di jalur audio: hanya VU yang sudah ada.
enum { MK_NORMAL = 0, MK_KEDIP, MK_PANIK1, MK_PANIK2, MK_NGANTUK, MK_TIDUR1, MK_TIDUR2, MK_SEMANGAT1, MK_SEMANGAT2,
       MK_BINGUNG1, MK_BINGUNG2, MK_CARI1, MK_CARI2, MK_AKSI1, MK_AKSI2, MK_SIAGA1, MK_SIAGA2 };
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
