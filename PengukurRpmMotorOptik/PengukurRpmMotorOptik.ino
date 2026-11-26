/*
  Pengukur RPM Motor dengan Sensor Optik + LCD I2C — ESP32
  ========================================================
  Cara kerja:
  Cakram berlubang (10 lubang) dipasang di poros motor. Sensor optik
  FC-51 (modul IR obstacle) dipasang menghadap cakram: tiap lubang
  lewat di depan sensor, output sensor turun ke LOW — satu pulsa.
  ESP32 menangkap pulsa itu lewat interrupt, menghitung pulsa tiap
  1 detik, lalu mengubahnya menjadi RPM (revolutions per minute)
  dan menampilkannya di LCD 16x2 I2C bersama putaran total dan
  RPM tertinggi. Kalau RPM melewati ambang, buzzer berbunyi
  sebagai peringatan sebelum motor bekerja terlalu berat.

  Rumus:
    RPM = pulsa per detik x 60 / jumlah lubang per putaran

  Kalibrasi: hitung jumlah lubang di cakrammu sekali saja, lalu
  ubah JUMLAH_LUBANG di bawah. Cakram 10 lubang berarti 10 pulsa
  per putaran penuh.

  Video penjelasan (60 detik): https://youtube.com/shorts/TuPF8R_K8Q8
  Repo: https://github.com/oerban70-cloud/pengukur-rpm-motor-optik
*/

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ---------- Konfigurasi pin ----------
const uint8_t PIN_SENSOR_OPTIK = 27;  // OUT sensor FC-51 -> GPIO27 (interrupt)
const uint8_t PIN_BUZZER       = 25;  // buzzer aktif HIGH -> GPIO25
const uint8_t PIN_LED_PULSA    = 2;   // LED bawaan board, berkedip tiap pulsa
const uint8_t PIN_SDA_LCD      = 21;  // SDA bus I2C
const uint8_t PIN_SCL_LCD      = 22;  // SCL bus I2C
const uint8_t ALAMAT_LCD       = 0x27;
const uint8_t KOLOM_LCD        = 16;
const uint8_t BARIS_LCD        = 2;

// ---------- Konfigurasi cakram & alarm ----------
// Cakram berlubang dengan 10 lubang: 10 pulsa per putaran penuh.
const uint8_t JUMLAH_LUBANG      = 10;
const uint16_t BATAS_RPM_ALARM   = 3000;  // buzzer bunyi bila RPM di atas ini
const uint16_t DURASI_BUNYI_MS   = 400;   // buzzer berbunyi 400 ms tiap alarm

// ---------- Konfigurasi waktu ----------
const unsigned long PERIODE_HITUNG_MS   = 1000;  // hitung RPM tiap 1 detik
const unsigned long JEDA_MIN_PULSA_US   = 1000;  // abaikan pulsa < 1 ms (pantulan)
const unsigned long DURASI_KEDIP_LED_MS = 50;    // LED menyala 50 ms tiap pulsa
const unsigned long BAUD_SERIAL         = 115200;

// ---------- State (dibagi dengan ISR) ----------
volatile unsigned long jumlahPulsa = 0;   // pulsa sejak awal (total)
volatile unsigned long waktuPulsaTerakhirUs = 0;
volatile bool pulsaBaru = false;

// ---------- State utama ----------
float rpmSaatIni      = 0.0;   // RPM saat ini
float rpmTertinggi    = 0.0;   // RPM tertinggi sejak dinyalakan
unsigned long putaranTotal = 0;  // putaran penuh sejak dinyalakan
unsigned long pulsaTerakhirDihitung = 0;
unsigned long waktuHitungTerakhirMs = 0;
unsigned long waktuLedMenyalaMs     = 0;
unsigned long waktuBuzzerMenyalaMs  = 0;
bool buzzerAktif = false;

LiquidCrystal_I2C lcd(ALAMAT_LCD, KOLOM_LCD, BARIS_LCD);

// Interrupt: dipanggil tiap lubang cakram lewat sensor (sinyal turun ke LOW).
// Hanya menghitung, tanpa delay dan tanpa akses LCD/Serial di sini.
void IRAM_ATTR saatLubangLewat() {
  unsigned long sekarang = micros();
  if (sekarang - waktuPulsaTerakhirUs >= JEDA_MIN_PULSA_US) {
    waktuPulsaTerakhirUs = sekarang;
    jumlahPulsa++;
    pulsaBaru = true;
  }
}

// Hitung RPM dari pulsa yang masuk selama satu periode.
// Dipanggil tiap PERIODE_HITUNG_MS dari loop().
void hitungRpm() {
  unsigned long sekarang = millis();
  unsigned long pulsaPeriode = jumlahPulsa - pulsaTerakhirDihitung;
  pulsaTerakhirDihitung = jumlahPulsa;

  // pulsa/detik x 60 detik = pulsa/menit; bagi lubang = putaran/menit.
  rpmSaatIni = (float)pulsaPeriode * 60.0 / (float)JUMLAH_LUBANG
             * (1000.0 / (float)PERIODE_HITUNG_MS);
  if (rpmSaatIni > rpmTertinggi) {
    rpmTertinggi = rpmSaatIni;
  }
  putaranTotal = jumlahPulsa / JUMLAH_LUBANG;
  waktuHitungTerakhirMs = sekarang;

  // Alarm: RPM melewati ambang -> buzzer berbunyi singkat.
  if (rpmSaatIni > (float)BATAS_RPM_ALARM && !buzzerAktif) {
    digitalWrite(PIN_BUZZER, HIGH);
    buzzerAktif = true;
    waktuBuzzerMenyalaMs = sekarang;
  }
}

// Tampilkan RPM, putaran total, dan RPM tertinggi di LCD.
void tampilkanLcd() {
  char barisAtas[KOLOM_LCD + 1];
  char barisBawah[KOLOM_LCD + 1];
  snprintf(barisAtas, sizeof(barisAtas), "RPM:%5.0f", rpmSaatIni);
  snprintf(barisBawah, sizeof(barisBawah), "P:%lu Mx:%4.0f",
           putaranTotal, rpmTertinggi);
  lcd.setCursor(0, 0);
  lcd.print(barisAtas);
  lcd.setCursor(0, 1);
  lcd.print(barisBawah);
}

// Kirim data ke Serial Monitor (untuk kalibrasi & debug).
void tampilkanSerial() {
  Serial.print("RPM: ");
  Serial.print(rpmSaatIni, 0);
  Serial.print(" | Maks: ");
  Serial.print(rpmTertinggi, 0);
  Serial.print(" | Putaran: ");
  Serial.print(putaranTotal);
  Serial.print(" | Pulsa total: ");
  Serial.println(jumlahPulsa);
}

void setup() {
  Serial.begin(BAUD_SERIAL);
  Serial.print("Cakram: ");
  Serial.print(JUMLAH_LUBANG);
  Serial.println(" lubang per putaran");

  pinMode(PIN_SENSOR_OPTIK, INPUT_PULLUP);  // FC-51 open-collector, butuh pull-up
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  pinMode(PIN_LED_PULSA, OUTPUT);
  digitalWrite(PIN_LED_PULSA, LOW);

  Wire.begin(PIN_SDA_LCD, PIN_SCL_LCD);
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Pengukur RPM");
  lcd.setCursor(0, 1);
  lcd.print("Motor ESP32");
  delay(1500);
  lcd.clear();

  // Interrupt di sisi turun: sensor FC-51 aktif LOW saat lubang lewat.
  attachInterrupt(digitalPinToInterrupt(PIN_SENSOR_OPTIK),
                  saatLubangLewat, FALLING);
  waktuHitungTerakhirMs = millis();
}

void loop() {
  unsigned long sekarang = millis();

  // LED berkedip singkat tiap pulsa baru (tanda sensor membaca lubang).
  if (pulsaBaru) {
    pulsaBaru = false;
    digitalWrite(PIN_LED_PULSA, HIGH);
    waktuLedMenyalaMs = sekarang;
  }
  if (waktuLedMenyalaMs != 0
      && sekarang - waktuLedMenyalaMs >= DURASI_KEDIP_LED_MS) {
    digitalWrite(PIN_LED_PULSA, LOW);
    waktuLedMenyalaMs = 0;
  }

  // Matikan buzzer setelah durasi bunyi habis.
  if (buzzerAktif && sekarang - waktuBuzzerMenyalaMs >= DURASI_BUNYI_MS) {
    digitalWrite(PIN_BUZZER, LOW);
    buzzerAktif = false;
  }

  // Hitung RPM dan tampilkan tiap 1 detik.
  if (sekarang - waktuHitungTerakhirMs >= PERIODE_HITUNG_MS) {
    hitungRpm();
    tampilkanLcd();
    tampilkanSerial();
  }
}
