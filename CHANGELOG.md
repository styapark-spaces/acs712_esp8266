# Changelog — ACS712 + ESP8266

Penomoran versi mengikuti SemVer (MAJOR.MINOR.PATCH). Versi yang sedang
berjalan tertulis di file `VERSION` dan di `FW_VERSION` (.ino) — ubah
keduanya bersamaan saat rilis.

## v1.0.0 — 2026-12-03

Rilis pertama. Ukur arus DC & AC 50 Hz dengan ACS712ELC-05B (±5A,
185 mV/A) dibaca ESP8266.

- Satu file sketch, dua mode: DC (rata-rata 100 sampel, default) dan
  AC 50 Hz RMS (sampling 100 ms = 5 periode). Ganti lewat
  `#define MODE_AC` atau perintah Serial `dc` / `ac`.
- Mendukung Wemos D1 mini / NodeMCU (A0 0–3,3V, langsung) dan chip
  ESP8266 polos / ESP-12 (pin TOUT, ADC 0–1V) lewat define
  `BARE_ESP12` + pembagi tegangan 40k/10k di OUT sensor (faktor 0,20)
  + kapasitor 100nF dari TOUT ke GND.
- Kalibrasi nol via perintah Serial `zero` (disimpan ke EEPROM),
  `reset` kembali ke 2,5V; perintah lain: `dc`, `ac`, `status`.
  Output Serial tiap 1 detik, 115200.
- Batas jujur: Wemos DC ke-clip di +4,32A, AC maks ~3,0A RMS;
  chip polos AC maks ~3,5A RMS. Resolusi ~17,4 mA/step (Wemos),
  ~26 mA/LSB (chip polos).
- Compile-verified: env `d1_mini` dan `esp12e`, keduanya SUCCESS.
- Belum diuji di hardware.
