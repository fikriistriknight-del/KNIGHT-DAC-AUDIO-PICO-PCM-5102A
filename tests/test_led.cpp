#include <cstdio>
#include <cassert>
#include "led_logic.h"
#include "maskot_logic.h"
int main() {
  for (uint8_t code = 1; code <= 7; code++) {
    LedState s; int blinks = 0; uint8_t prev = 0;
    for (uint32_t t = 0; t < LedState::cycleMs(code); t += 10) { uint8_t v = s.step(t, code, true, 500); if (v && !prev) blinks++; prev = v; }
    assert(blinks == code);
  }
  LedState m; assert(m.step(0, 0, false, 900) == 4); assert(m.step(10, 0, true, 1000) == 255);
  MaskotExtra x;
  assert(x.step(1000, MK_NORMAL, true, false, 30, 300, false, false, false, false) == MK_SENANG);
  assert(x.step(9000, MK_NORMAL, true, false, 80, 300, false, false, false, false) == MK_KAGET);
  assert(x.step(20000, MK_PANIK1, true, false, 80, 300, true, false, false, false) == MK_PANIK1);
  assert(x.step(20000, MK_NORMAL, false, true, 80, 0, false, false, false, false) == MK_SSST);
  puts("test_led: LOLOS"); return 0;
}
