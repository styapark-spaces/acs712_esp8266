// acs712_esp8266.ino — ACS712ELC-05B + ESP8266 (Wemos D1 mini / NodeMCU)
// Park, 2026-12-02. Satu file, dua mode: DC (default) dan AC 50 Hz (RMS).
//
// WIRING (Wemos D1 mini — paling gampang, sudah ada pembagi tegangan di A0):
//   ACS712 VCC -> VIN / 5V Wemos
//   ACS712 GND -> GND
//   ACS712 OUT -> A0
//   ACS712 IP+ / IP- -> SERI dengan jalur arus yang diukur (perhatikan arah:
//                      arus IP+ -> IP- = bacaan positif)
//   + kapasitor 0,1uF di VCC-GND ACS712, dekat modul
//
//   ESP-01 / ESP-01S TIDAK ADA pin A0 -> tidak bisa langsung. Pakai Wemos /
//   NodeMCU / ESP-12, atau tambah ADC eksternal ADS1115.
//
// WIRING (chip ESP8266 polos — pin TOUT, ADC 0-1V):
//   ACS712 VCC -> 5V (wajib 5V, bukan 3,3V — kalau 3,3V, 0A bukan 2,5V)
//   ACS712 GND -> GND
//   ACS712 OUT --[40k]--+-- TOUT (A0 di Arduino core)
//                       |
//                      [10k]
//                       |
//                      GND
//   + kapasitor 100nF dari TOUT ke GND untuk meredam noise.
//   Pembagi 40k/10k = 0,20: 0A -> 0,50V di TOUT (ADC ~512),
//   +5A -> 0,685V (~701), -5A -> 0,315V (~323). Sensitivitas di ADC
//   37 mV/A, ~26 mA per LSB. Satu resistor seri saja TIDAK bisa:
//   input ADC high-impedance, tidak ada arus -> tidak ada tegangan
//   yang jatuh di resistor seri, ADC tetap melihat 2,5V penuh.
//   Set BARE_ESP12 = true di bawah untuk mode ini.
//
// ANGKA DASAR (ACS712ELC-05B, dari datasheet):
//   Range +-5A, sensitivitas 185 mV/A, output 0A = 2,5V
//   -5A = 1,575V | 0A = 2,5V | +5A = 3,425V
//
// BATAS WEMOS (A0 0-3,3V, 10-bit, 1024 step):
//   DC: +5A keluar 3,425V -> ke-CLIP di +4,32A. Sisi negatif -5A masih aman.
//   AC: puncak sinus ikut ke-clip juga -> maks ~3,0A RMS di Wemos.
//       Mau ukur AC lebih besar? Pakai ACS712-20A (100 mV/A) atau -30A (66 mV/A),
//       tinggal ubah SENSITIVITAS di bawah.
//   Resolusi kasar: ~17,4 mA/step ADC. ACS712 noisy -> wajib rata-rata (DC)
//   atau sampling penuh 1 periode (AC). Jangan baca analogRead mentah sekali.
//
// KALIBRASI NOL (penting — 0A jarang pas 2,5V):
//   1. Lepas beban (arus benar-benar 0A), buka Serial Monitor 115200.
//   2. Ketik: zero   -> offset nol diukur & disimpan ke EEPROM.
//   3. Ketik: reset  -> kembali ke 2,5V.
//   Perintah Serial lain: dc | ac | status
//
// AC 220V: matikan listrik dulu sebelum wiring IP+ / IP-. Jangan sentuh
// modul saat live. Sketch ini HANYA mengukur arus, bukan tegangan PLN.
//
// Lisensi: kode ini ditulis untuk park, bebas dipakai. ACS712 adalah produk
// Allegro MicroSystems (datasheet publik, bukan kode berlisensi yang dikutip).

#include <Arduino.h>
#include <EEPROM.h>

// ---------- KONFIGURASI — ubah di sini ----------
#define MODE_AC false        // false = DC (default), true = AC 50 Hz RMS
#define BARE_ESP12 false     // true = ESP8266 polos / chip telanjang (pin TOUT,
                             //   ADC 0-1V) + pembagi 40k/10k di OUT.
                             //   false = Wemos/NodeMCU (A0 0-3,3V)
#define FW_VERSION "1.0.0"   // versi firmware — ubah bersamaan dengan file VERSION
#define SENSITIVITAS 0.185   // V/A — 05B = 0,185 | 20A = 0,100 | 30A = 0,066
#define PIN_ADC A0
#define EEPROM_ADDR_ZERO 0   // float offset-nol tersimpan di sini

// ---------- KONSTANTA TURUNAN — jangan diubah ----------
#if BARE_ESP12
  #define ADC_REF 1.0        // ESP8266 polos: ADC (TOUT) 0-1V
  #define DIVIDER 0.20       // 10k / (40k + 10k) = 0,20
#else
  #define ADC_REF 3.3        // Wemos/NodeMCU: A0 sudah dibagi ke 0-3,3V
  #define DIVIDER 1.0
#endif

float zeroVolt = 2.5;        // tegangan OUT saat 0A (hasil kalibrasi)
bool modeAC = MODE_AC;

float adcKeVoltSensor(int adc) {
  float voltAdc = adc * ADC_REF / 1023.0;
  return voltAdc / DIVIDER;  // kembalikan ke tegangan asli OUT sensor
}

// --- DC: rata-rata 100 sampel (ngilangin noise ACS712) ---
float bacaArusDC() {
  long sum = 0;
  for (int i = 0; i < 100; i++) {
    sum += analogRead(PIN_ADC);
    delay(2);
  }
  float volt = adcKeVoltSensor(sum / 100.0);
  return (volt - zeroVolt) / SENSITIVITAS;
}

// --- AC: sampling 100 ms (= 5 periode 50 Hz), hitung RMS ---
float bacaArusAC() {
  unsigned long t0 = millis();
  long sumSq = 0;            // jumlah kuadrat (dalam unit ADC, biar cepat)
  long n = 0;
  // Nol dalam unit ADC (bukan volt) supaya loop tetap ringan:
  int adcZero = (int)(zeroVolt * DIVIDER / ADC_REF * 1023.0);
  while (millis() - t0 < 100) {
    int d = analogRead(PIN_ADC) - adcZero;
    sumSq += (long)d * d;
    n++;
  }
  float rmsAdc = sqrt((float)sumSq / n);
  float rmsVolt = rmsAdc * ADC_REF / 1023.0 / DIVIDER;
  return rmsVolt / SENSITIVITAS;   // Ampere RMS
}

void simpanZero() { EEPROM.put(EEPROM_ADDR_ZERO, zeroVolt); EEPROM.commit(); }

void kalibrasiNol() {
  long sum = 0;
  for (int i = 0; i < 200; i++) { sum += analogRead(PIN_ADC); delay(2); }
  zeroVolt = adcKeVoltSensor(sum / 200.0);
  simpanZero();
  Serial.print("Nol baru tersimpan: ");
  Serial.print(zeroVolt, 3);
  Serial.println(" V  (pastikan arus memang 0A saat kalibrasi!)");
}

void setup() {
  Serial.begin(115200);
  EEPROM.begin(16);
  float tersimpan;
  EEPROM.get(EEPROM_ADDR_ZERO, tersimpan);
  // Pakai nilai tersimpan hanya kalau masuk akal (2,0-3,0V); kalau EEPROM
  // masih kosong (0xFF...), tetap 2,5V.
  if (tersimpan > 2.0 && tersimpan < 3.0) zeroVolt = tersimpan;
  Serial.println();
  Serial.print("ACS712ELC-05B + ESP8266 siap. Versi ");
  Serial.println(FW_VERSION);
  Serial.print("Mode: "); Serial.println(modeAC ? "AC (RMS 50 Hz)" : "DC");
  Serial.print("Nol: "); Serial.print(zeroVolt, 3); Serial.println(" V");
  Serial.println("Perintah: dc | ac | zero | reset | status");
}

void loop() {
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim(); cmd.toLowerCase();
    if (cmd == "zero")        kalibrasiNol();
    else if (cmd == "reset")  { zeroVolt = 2.5; simpanZero(); Serial.println("Nol kembali ke 2,5V."); }
    else if (cmd == "dc")     { modeAC = false; Serial.println("Mode DC."); }
    else if (cmd == "ac")     { modeAC = true;  Serial.println("Mode AC (RMS)."); }
    else if (cmd == "status") {
      Serial.print("Mode: "); Serial.print(modeAC ? "AC" : "DC");
      Serial.print(" | Nol: "); Serial.print(zeroVolt, 3); Serial.println(" V");
    }
  }

  float arus = modeAC ? bacaArusAC() : bacaArusDC();
  float volt = adcKeVoltSensor(analogRead(PIN_ADC));
  Serial.print(modeAC ? "Irms: " : "I: ");
  Serial.print(arus, 3);
  Serial.print(" A  |  Vout: ");
  Serial.print(volt, 3);
  Serial.println(" V");
  delay(1000);
}
