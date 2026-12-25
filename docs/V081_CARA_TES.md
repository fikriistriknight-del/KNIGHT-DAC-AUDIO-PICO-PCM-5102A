# KnightOS 0.8.1

## Ambil UF2 (GitHub)
1. Unggah semua isi folder ini ke repo (termasuk folder .github).
2. Tab Actions -> "Build KNIGHT DAC RP2040 Firmware" -> Run workflow.
3. Job "Compile" hijau -> unduh artefak knight-dac-v0.8.1-rp2040-uf2. Merah -> kirim log errornya.
4. Simpan UF2 langkah 4 untuk kembali bila bermasalah.

## Tes (Audio Detection tetap OFF dulu)
1. Putar musik 1-2 jam: tidak tersendat, tidak reset, tidak putus.
2. Kartu "MASKOT OLED & AUDIO DETECTION": coba tiap tampilan, posisi, dan baris. Cabut-colok: pilihan tersimpan.
3. Baterai HP muncul bila web tersambung.

## Audio Detection (hanya bila rangkaian terpasang; skema di SKEMA_TDA1308_ADC.md)
Ukur GP26/GP27 ke GND sekitar 1,65 V sebelum menyalakan. Nyalakan, lalu tes musik lagi 1-2 jam.
Tidak disimpan: setelah cabut-colok kembali OFF. Tidak menurunkan volume/gain.
