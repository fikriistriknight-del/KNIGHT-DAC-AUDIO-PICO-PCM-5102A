#include "check.h"
#include "../src/burnin.h"
int main() {
  BurnIn b; BurnFrame f = b.step(1000, false, 66, 0, 64, false);
  CHECK(!f.kanan && f.y == 0 && f.tx == 66, "diam di kiri");
  b.step(60000, false, 66, 0, 64, false);
  f = b.step(60900, false, 66, 0, 64, false); CHECK(f.y == 64, "tenggelam penuh saat teks geser");
  f = b.step(61900, false, 66, 0, 64, false); CHECK(f.kanan && f.tx == 0, "muncul di kanan");
  CHECK(f.y >= 0 && f.y <= 64, "y dalam batas");
  REPORT("test_burnin");
}
