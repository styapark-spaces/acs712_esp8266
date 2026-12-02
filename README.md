# ACS712 + ESP8266 — ukur arus DC & AC 50 Hz

Ukur arus dengan sensor Hall ACS712ELC-05B (±5 A, 185 mV/A) dibaca
ESP8266. Satu file, dua mode: DC (rata-rata 100 sampel) dan AC 50 Hz
RMS (sampling 100 ms). Mendukung Wemos D1 mini / NodeMCU (A0 0–3,3V)
dan chip ESP8266 polos / ESP-12 (pin TOUT, ADC 0–1V + pembagi 40k/10k).

## Versi

Versi saat ini: **v1.0.0** (lihat file `VERSION`).
Penomoran mengikuti SemVer (MAJOR.MINOR.PATCH); riwayat perubahan ada di
`CHANGELOG.md`. Versi firmware juga dicetak di Serial saat boot.
Saat rilis baru: ubah `VERSION` + `FW_VERSION` (.ino) + tambah entri
`CHANGELOG.md` bersamaan.

## Struktur file

| File | Isi |
|---|---|
| `acs712_esp8266.ino` | Satu-satunya file sketch: baca ADC, mode DC/AC, perintah Serial |
| `platformio.ini` | 2 env PlatformIO (`d1_mini`, `esp12e`) |
| `README.md` | File ini |
| `VERSION` | Nomor versi saat ini |
| `CHANGELOG.md` | Riwayat perubahan per versi |

## Cara pakai

### 1. Wiring — Wemos D1 mini / NodeMCU (paling gampang)

A0 Wemos sudah ada pembagi tegangan, range-nya 0–3,3V. Langsung saja:

```
ACS712 VCC -> VIN / 5V Wemos
ACS712 GND -> GND
ACS712 OUT -> A0
ACS712 IP+ / IP- -> SERI dengan jalur arus yang diukur
                  (arus IP+ -> IP- = bacaan positif)
+ kapasitor 0,1uF di VCC-GND ACS712, dekat modul
```

### 2. Wiring — chip ESP8266 polos / ESP-12 (pin TOUT, ADC 0–1V)

OUT sensor 2,5V (saat 0A) melebihi range ADC 1V, jadi wajib pembagi:

```
ACS712 VCC -> 5V (wajib 5V, bukan 3,3V — kalau 3,3V, 0A bukan 2,5V)
ACS712 GND -> GND
ACS712 OUT --[40k]--+-- TOUT (A0 di Arduino core)
                    |
                   [10k]
                    |
                   GND
+ kapasitor 100nF dari TOUT ke GND untuk meredam noise.
```

Pembagi 40k/10k = 0,20: 0A -> 0,50V di TOUT (ADC ~512),
+5A -> 0,685V (~701), -5A -> 0,315V (~323). Sensitivitas di ADC
37 mV/A, ~26 mA per LSB. Satu resistor seri saja TIDAK bisa:
input ADC high-impedance, tidak ada arus -> tidak ada tegangan
yang jatuh di resistor seri, ADC tetap melihat 2,5V penuh.
Set `BARE_ESP12 = true` di sketch untuk mode ini.

ESP-01 / ESP-01S TIDAK ADA pin A0 -> tidak bisa langsung. Pakai
Wemos / NodeMCU / ESP-12, atau tambah ADC eksternal ADS1115
(belum ada di repo ini).

### 3. Build + upload

**PlatformIO:**
```
pio run -t upload -e d1_mini    # Wemos D1 mini
pio run -t upload -e esp12e     # ESP-12 / chip polos
```

**Arduino IDE:**
- Buka `acs712_esp8266.ino` (seluruh isi folder ikut terbuka).
- Board: "LOLIN(WEMOS) D1 R2 & mini" (Wemos) atau "Generic ESP8266
  Module" (ESP-12).

### 4. Pilih mode

Di sketch, ubah satu baris (default DC):

```
#define MODE_AC false   // false = DC, true = AC 50 Hz RMS
#define BARE_ESP12 false // true = chip polos (TOUT + pembagi 40k/10k)
```

Atau tanpa edit file, lewat Serial Monitor (115200): ketik `dc`
atau `ac`. Output tiap 1 detik.

### 5. Kalibrasi nol (sekali, penting — 0A jarang pas 2,5V)

1. Lepas beban (arus benar-benar 0A), buka Serial Monitor 115200.
2. Ketik: `zero` -> offset nol diukur & disimpan ke EEPROM.
3. Ketik: `reset` -> kembali ke 2,5V.

Perintah Serial lain: `dc` | `ac` | `status`.

## Batas yang perlu diketahui

- **Wemos (A0 0–3,3V):** DC ke-clip di +4,32A (karena +5A keluar
  3,425V). AC: puncak sinus ikut ke-clip -> maks ~3,0A RMS.
- **Chip polos (TOUT + pembagi 40k/10k):** AC maks ~3,5A RMS
  (dibatasi sensor ±5A puncak, bukan ADC).
- Mau ukur arus lebih besar? Pakai ACS712-20A (100 mV/A) atau
  -30A (66 mV/A), tinggal ubah `SENSITIVITAS` di sketch.
- Resolusi kasar: ~17,4 mA/step di Wemos, ~26 mA/LSB di chip polos.
  ACS712 noisy -> wajib rata-rata (DC) atau sampling penuh 1 periode
  (AC). Jangan baca `analogRead` mentah sekali.
- Sketch ini HANYA mengukur arus, bukan tegangan PLN. Untuk hitung
  daya (watt), kalikan arus RMS dengan tegangan mains terukur
  (bukan 220V nominal — di lapangan sering 230V+).

## Keselamatan — AC 220V

- Matikan listrik dulu sebelum wiring IP+ / IP-.
- Jangan sentuh modul saat live.
- ACS712 punya isolasi 2,1 kV RMS antara jalur arus (IP+/IP-) dan
  rangkaian sensor — tapi tetap perlakukan sisi mains dengan hormat.

## Lisensi

Kode ini ditulis untuk park, bebas dipakai (MIT — lihat `LICENSE`).
ACS712 adalah produk Allegro MicroSystems (datasheet publik, bukan
kode berlisensi yang dikutip).
