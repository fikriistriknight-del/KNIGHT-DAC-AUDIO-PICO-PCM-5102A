# Skema aman TDA1308 -> ADC Pico

## Komponen
- 2x kapasitor 1 uF (film atau keramik, tanpa polaritas)
- 2x resistor 47 k
- 4x resistor 100 k
- 2x kapasitor 220 pF

## Rangkaian (buat dua: KIRI ke GP26, KANAN ke GP27)

    Output TDA1308 --||---[47k]---+----------+----------+------ GP26 / GP27
    (paralel dgn      1uF         |          |          |
     jack headphone)            [100k]     [100k]    [220pF]
                                  |          |          |
                              3V3(OUT)     AGND       AGND
                              (pin 36)    (pin 33)   (pin 33)

- GP26 = pin fisik 31, GP27 = pin fisik 32.

## WAJIB dicek dengan multimeter SEBELUM menyambung ke GP26/GP27
1. **Ground modul TDA1308.** Mode beep, kabel dicabut: GND jack output harus nyambung ke GND catu daya modul.
   Kalau tidak nyambung (modul pakai "virtual ground"), JANGAN lanjut; skema ini tidak cocok.
2. Modul diberi daya 3,3-5 V saja, ground-nya disatukan dengan Pico.
3. Nyalakan, ukur titik sambungan (yang akan masuk GP26/GP27) ke GND: harus sekitar **1,6-1,7 V**.
4. Putar musik keras: tegangan DC tetap di sekitar itu, dan tidak pernah di atas 3,3 V.


## Titik sadap (penting untuk rangkaian dengan resistor seri 330 ohm)
Sambungkan kapasitor 1 uF ke output TDA1308 **sebelum** resistor 330 ohm. Kalau disadap sesudahnya (di jack),
sinyal jadi sangat kecil karena terbagi oleh IEM. Rakit dengan semua daya mati.

## Osiloskop
`KAD ON` lalu `SCOPE ON` (atau tombol di web). Bawaan OFF. Hanya untuk melihat bentuk gelombang: 10,7 ms,
di atas kira-kira 3 kHz gambarnya tidak akurat.
