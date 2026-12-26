// Menguji logika anti-klik yang SAMA dengan yang dipakai firmware (src/anti_click.h) + ring asli.
// Bukan uji hardware: tidak bisa membuktikan klik hilang di telinga.
#include "check.h"
#include "../src/anti_click.h"
#include <math.h>
#include <stdlib.h>
#include <vector>
#include <algorithm>

static const double PI_ = 3.14159265358979323846;
static const double AMP = 0.5 * 2147483647.0;

struct Sim {
  AudioRingBuffer* ring = new AudioRingBuffer();
  Playout p; Dither d;
  uint32_t sr, n = 0;
  std::vector<int32_t> pre, wire;          // sebelum dither / yang sampai ke I2S
  explicit Sim(uint32_t r) : sr(r) { p.setRate(r); }
  ~Sim() { delete ring; }
  int32_t sig(uint32_t i) const { return (int32_t)(AMP * sin(2.0 * PI_ * 200.0 * i / sr)) & ~0xFF; }
  void feed(uint32_t k, bool silence = false) {
    for (uint32_t i = 0; i < k; i++) { int32_t v = silence ? 0 : sig(n++) >> 8; ring->push(v, v); }
  }
  void run(uint32_t k, bool play) {
    auto proc = [](const StereoSample24& s, int32_t& l, int32_t& r) { l = (int32_t)((uint32_t)s.l << 8); r = (int32_t)((uint32_t)s.r << 8); };
    auto emit = [this](int32_t l, int32_t r) { pre.push_back(l); d.apply(l, r); wire.push_back(l); };
    for (uint32_t i = 0; i < k; i++) p.musicFrame(*ring, play, proc, emit);
  }
  // putar: ring dijaga sekitar 2048
  void playSteady(uint32_t k) { for (uint32_t i = 0; i < k; i++) { if (ring->available() < 2048) feed(1); run(1, true); } }
  // lompatan antar-sampel terbesar dibanding lompatan alami sinus
  double worstStep(size_t from = 1) const {
    const double own = AMP * 2.0 * PI_ * 200.0 / sr;
    double m = 0;
    for (size_t i = from; i < pre.size(); i++) m = std::max(m, fabs((double)pre[i] - pre[i - 1]));
    return m / own;
  }
  uint32_t longestZero() const {
    uint32_t best = 0, cur = 0;
    for (int32_t v : wire) { cur = v == 0 ? cur + 1 : 0; best = std::max(best, cur); }
    return best;
  }
};

int main() {
  // Fade 8 ms di semua sample rate (diminta 5-10 ms)
  for (uint32_t sr : {44100u, 48000u, 96000u}) {
    Fader f; f.setRate(sr);
    uint32_t n = 0; while (f.pos < 65536U) { f.up(); n++; }
    const double ms = 1000.0 * n / sr;
    CHECK(ms > 5.0 && ms <= 10.0, "fade %u Hz = %.2f ms", (unsigned)sr, ms);
    CHECK(f.apply(0x7FFFFF00) == 0x7FFFFF00 && f.apply(-2147483647 - 1) == -2147483647 - 1, "gain penuh = identik");
  }

  for (uint32_t sr : {44100u, 48000u, 96000u}) {
    // STOP (alt 0) pada banyak fase gelombang
    double worst = 0;
    for (int k = 0; k < 32; k++) {
      Sim s(sr); s.feed(2048); s.playSteady(3000 + k * 17);
      s.run(2000, false);
      worst = std::max(worst, s.worstStep());
      CHECK(s.ring->available() == 0, "sisa buffer dibuang setelah fade");
      CHECK(s.pre.back() == 0, "berakhir di nol");
    }
    CHECK(worst < 2.0, "STOP %u Hz: lompatan terburuk %.2fx sinyal", (unsigned)sr, worst);

    // Sisa buffer benar-benar dipakai untuk fade (bukan langsung dibuang)
    { Sim s(sr); s.feed(2048); s.playSteady(3000);
      const uint32_t before = s.ring->available(); s.run(100, false);
      CHECK(before - s.ring->available() == 100, "fade-out memakai sisa buffer"); }

    // Host berhenti mengirim (underrun), lalu lanjut
    { Sim s(sr); s.feed(2048); s.playSteady(3000);
      s.run(5000, true);
      CHECK(s.p.underruns == 1, "satu underrun tercatat: %u", (unsigned)s.p.underruns);
      CHECK(s.pre.back() == 0, "senyap saat kosong");
      s.feed(1000); s.run(500, true);
      CHECK(s.pre.back() == 0, "menunggu isi ulang");
      s.feed(1100); s.playSteady(3000);
      CHECK(s.worstStep() < 2.0, "underrun %u Hz: lompatan %.2fx", (unsigned)sr, s.worstStep());
      CHECK(s.longestZero() < 1024, "tidak pernah 1024 nol: %u", (unsigned)s.longestZero()); }

    // clear() dari USB saat masih bunyi
    { Sim s(sr); s.feed(2048); s.playSteady(3137);
      s.ring->clear(); s.run(1500, true);
      CHECK(s.worstStep() < 2.0 && s.pre.back() == 0, "clear(): lompatan %.2fx", s.worstStep()); }

    // Musik hening (masih play) dan idle tanpa stream
    { Sim s(sr); s.feed(2048, true);
      for (int i = 0; i < 20000; i++) { if (s.ring->available() < 2048) s.feed(1, true); s.run(1, true); }
      CHECK(s.longestZero() <= AC_QUIET_FRAMES, "hening saat play: nol terpanjang %u", (unsigned)s.longestZero());
      s.run(20000, false);
      CHECK(s.longestZero() <= AC_QUIET_FRAMES, "idle: nol terpanjang %u", (unsigned)s.longestZero()); }
  }

  // Dither: tepat +/-1 LSB 24-bit, dan sinyal tidak hening tidak pernah diubah
  { Dither d; int32_t l = 0, r = 0;
    for (int i = 0; i < 1000; i++) { l = r = 0; d.apply(l, r); }
    CHECK((l == 256 || l == -256) && l == r, "dither = 1 LSB 24-bit");
    l = 0; r = 123456 << 8; d.apply(l, r);
    CHECK(l == 0 && r == (123456 << 8), "satu kanal berbunyi: tidak disentuh");
    l = 256; r = 0; d.apply(l, r); CHECK(l == 256 && r == 0, "1 LSB asli dari lagu tidak diubah"); }

  // Bit-Perfect: keadaan mantap identik bit per bit
  { Sim s(48000); s.feed(2048); s.playSteady(6000);
    bool same = true;
    for (uint32_t i = 2500; i < 6000; i++) same &= s.wire[i] == (int32_t)((uint32_t)(s.sig(i) >> 8) << 8);
    CHECK(same, "keluaran identik setelah fade-in selesai"); }

  // TEST ON / OFF saat musik jalan
  { static int32_t tab[48];
    for (int i = 0; i < 48; i++) tab[i] = (int32_t)(AMP * 0.5 * sin(2.0 * PI_ * i / 48));
    Sim s(48000); s.feed(2048); s.playSteady(3007);
    auto emit = [&s](int32_t l, int32_t) { s.pre.push_back(l); };
    int guard = 0;
    while (!s.p.updateTone(true) && guard++ < 2000) s.run(1, false);
    CHECK(s.p.toneMode && s.pre.back() == 0, "nada mulai setelah musik senyap");
    for (int i = 0; i < 2011; i++) { s.p.updateTone(true); s.p.toneFrame(true, tab, 48, emit); }
    guard = 0;
    while (s.p.updateTone(false) && guard++ < 2000) s.p.toneFrame(false, tab, 48, emit);
    CHECK(!s.p.toneMode && s.pre.back() == 0, "nada selesai di nol");
    double m = 0;
    for (size_t i = 1; i < s.pre.size(); i++) m = std::max(m, fabs((double)s.pre[i] - s.pre[i - 1]));
    CHECK(m < 1.3 * AMP * 0.5 * 2.0 * PI_ / 48.0, "TEST ON/OFF tanpa lompatan"); }

  // Selama nada: ring dikuras, tidak ada audio lama yang tersisa
  { Sim s(48000); s.feed(2048); s.playSteady(3000);
    s.p.drain(*s.ring);
    CHECK(s.ring->available() == 0 && !s.p.primed, "ring kosong saat mode nada"); }

  // Ganti sumber nada: fade dulu, tetap di mode nada, lalu keluar setelah senyap
  { Sim s(48000);
    auto emit = [&s](int32_t l, int32_t) { s.pre.push_back(l); };
    CHECK(s.p.updateTone(2U) && s.p.toneSrc == 2U, "GEN mulai tanpa musik");
    for (int i = 0; i < 1000; i++) s.p.toneSample(true, 1000000, 1000000, emit);
    s.p.updateTone(3U);
    CHECK(s.p.toneSrc == 2U, "sumber belum berganti sebelum senyap");
    int guard = 0;
    while (s.p.toneSrc == 2U && guard++ < 2000) { s.p.toneSample(false, 1000000, 1000000, emit); s.p.updateTone(3U); }
    CHECK(s.p.toneMode && s.p.toneSrc == 3U && s.pre.back() == 0, "berganti di titik nol");
    CHECK(!s.p.updateTone(0U), "selesai setelah senyap"); }

  REPORT("test_anti_click");
}
