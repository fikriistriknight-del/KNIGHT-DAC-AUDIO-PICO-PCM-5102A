#include <cassert>
#include <cstdio>
#include "fx5.h"
int main(){
  Fx5State f;
  for(int i=0;i<96000;i++){ int32_t a=(i*7919)%200000000-100000000,b=-a/3,l=a,r=b; f.process(l,r,true,30); assert(l==a&&r==b); }
  g_fx5Bits=FX5_AVOL|FX5_LOUD|FX5_TRANS|FX5_WIDE|FX5_MICRO;
  for(int i=0;i<480000;i++){ int32_t v=(i%48<24)?3000000:-3000000,l=v,r=v/2; f.process(l,r,true,20); assert(l<=134217727&&l>=-134217728); }
  g_fx5Bits=0; int32_t prev=0,l=0,r=0;
  for(int i=0;i<200000;i++){ l=r=10000000; f.process(l,r,false,100); if(i) assert(l-prev<2000&&prev-l<2000); prev=l; }
  assert(l==10000000&&f.avGain==65536&&f.head==65536);
  // Transient: hentakan keras setelah bagian pelan tidak boleh membuat gain anjlok (dulu overflow int32)
  g_fx5Bits=FX5_TRANS;
  { Fx5State t; for(int i=0;i<57600;i++){ int32_t x=i<48000?950000:95000000, a=x, b=x; t.process(a,b,false,100); if(i>=48000) assert(a>x/10*7); } }
  g_fx5Bits=0;
  // Generator berdiri sendiri (dipakai di luar DSP): bersuara, lalu mati setelah 60 detik @48 kHz
  { Fx5State t; int32_t l = 0, r = 0, pk = 0; g_fx5Gen = GEN_L;
    for (uint32_t i = 0; i < 48000U * 60U; i++) { t.generate(GEN_L, l, r); if (l > pk) pk = l; assert(r == 0); }
    assert(pk > 3000000 && g_fx5Gen == GEN_L);
    t.generate(GEN_L, l, r); assert(l == 0 && g_fx5Gen == GEN_OFF); }
  // Gain harus sampai ke target dari kedua arah, dan puncak di atas skala penuh tidak dipotong di sini
  { int32_t g = 65536;
    for (int i = 0; i < 400000; i++) g = fx5Slew(g, 80000, 14);
    assert(g == 80000);
    for (int i = 0; i < 400000; i++) g = fx5Slew(g, 32768, 14);
    assert(g == 32768);
    g_fx5Bits = FX5_MONO; Fx5State t; int32_t a = 300000000, b = 300000000; t.process(a, b, false, 100);
    assert(a == 300000000 && b == 300000000); g_fx5Bits = 0; }
  puts("fx5 OK");
}
