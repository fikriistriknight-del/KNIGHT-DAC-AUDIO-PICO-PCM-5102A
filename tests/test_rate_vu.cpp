// Tes: gerbang sample rate 200 ms dan kompensasi VU (logika yang sama dengan firmware).
#include "check.h"
#include "../src/rate_gate.h"
#include "../src/vu_comp.h"
#include "../src/maskot_logic.h"
#include <initializer_list>

int main() {
  RateGate g;
  CHECK(g.update(48000, 0) == 48000 && !g.pending(), "nilai pertama langsung");
  CHECK(g.update(96000, 1000) == 48000 && g.pending(), "baru berubah: ditahan");
  CHECK(g.update(96000, 1199) == 48000, "199 ms: masih ditahan");
  CHECK(g.update(96000, 1200) == 96000 && !g.pending(), "200 ms: dipakai");
  g.update(44100, 2000); g.update(96000, 2100);
  CHECK(g.update(96000, 2400) == 96000 && !g.pending(), "balik lagi sebelum 200 ms: tidak ganti");
  g.update(44100, 3000); g.update(48000, 3150);
  CHECK(g.update(48000, 3300) == 96000, "berubah lagi: hitungan diulang");
  CHECK(g.update(48000, 3350) == 48000, "stabil 200 ms");
  g.update(96000, 0xFFFFFFF0U);
  CHECK(g.update(96000, 0x000000C0U) == 96000, "aman saat millis() meluap");

  const int32_t full = 1 << 27;
  CHECK(vuCompensate(500, full / 2, 0) == 500, "volume penuh: tidak diubah");
  for (int db : {-10, -20, -40, -60}) {
    const int32_t peak = (int32_t)((full / 2) * pow(10.0, db / 20.0));
    const uint32_t v = vuCompensate((uint32_t)((int64_t)peak * 1000 / full), peak, db * 10);
    CHECK(v >= 498 && v <= 502, "volume %d dB: VU tetap ~500 (%u)", db, (unsigned)v);
  }
  CHECK(vuCompensate(0, 0, -300) == 0, "hening tetap nol");
  CHECK(vuCompensate(0, 100, -960) == 0, "volume minimum: nol");
  CHECK(vuCompensate(900, full, -200) == 1000, "dibatasi 1000");
  // Maskot semangat 96 kHz
  auto hype = [](uint8_t m) { return m == MK_SEMANGAT1 || m == MK_SEMANGAT2; };
  auto panik = [](uint8_t m) { return m == MK_PANIK1 || m == MK_PANIK2; };
  MaskotState m;
  CHECK(hype(m.step(1000, true, 1, false, true, true)), "96k volume kecil: semangat");
  CHECK(panik(m.step(1100, true, 1, true, true, true)), "panik diutamakan");
  CHECK(hype(m.step(3200, true, 1, false, true, true)), "habis panik: semangat lagi");
  CHECK(hype(m.step(6000, true, 0, false, true, false)), "jeda 2,8 dtk: ditahan");
  CHECK(!hype(m.step(6300, true, 0, false, true, false)), "hening > 3 dtk: lepas");
  CHECK(m.step(15000, true, 0, false, true, false) == MK_NGANTUK, "pause lama: ngantuk");
  m.step(20000, true, 1, false, true, true);
  CHECK(!hype(m.step(20100, false, 0, false, false, false)), "stop/mute: langsung lepas");
  MaskotState a;
  a.step(0, true, 100, false);
  CHECK(!hype(a.step(100, true, 599, false)), "48k VU sedang: tidak semangat");
  CHECK(hype(a.step(200, true, 600, false)), "48k VU kencang: aturan lama");
  MaskotState w;
  CHECK(hype(w.step(0xFFFFFF00U, true, 1, false, true, true)), "dekat millis meluap");
  CHECK(hype(w.step(0x00000100U, true, 0, false, true, false)), "lewat meluap: ditahan");
  REPORT("test_rate_vu");
}
