#include <cstdio>
#include <cstring>
#include "hang_logic.h"
static int ok = 0, bad = 0;
#define T(c) do { if (c) ok++; else { bad++; printf("GAGAL baris %d\n", __LINE__); } } while (0)
int main() {
  T(!hangStalled(1000, 0));
  T(!hangStalled(HANG_STALL_US - 1, 0));
  T(hangStalled(HANG_STALL_US, 0));
  T(!hangStalled(100, 0xFFFFFF00u));                    // micros berputar balik, tidak macet
  T(hangStalled(HANG_STALL_US, 0xFFFFFF00u));           // berputar balik, memang macet
  char b[96]; HangRec r = {};
  r.aliveMs = 4321999; hangLineAlive(b, sizeof b, r);  T(strstr(b, "ke-4321") != nullptr);
  hangLineSnap(b, sizeof b, r);                        T(strstr(b, "tidak tertangkap") != nullptr);
  r.snap = HANG_MAGIC; r.pc = 0x10001234; r.lr = 0x20000001; r.irq = 63; r.crumb = 121; r.stallMs = 4999;
  hangLineSnap(b, sizeof b, r);
  T(strstr(b, "PC=0x10001234") && strstr(b, "tahap=121") && strstr(b, "4999ms"));
  printf("test_hang: %d lolos, %d gagal\n", ok, bad);
  return bad ? 1 : 0;
}
