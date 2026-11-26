# Pengukur RPM Motor — ESP32 + Sensor Optik + LCD I2C

Motor berputar ribuan kali per menit, tapi angkanya tak pernah kelihatan?
Alat kecil ini yang mengukurnya: cakram berlubang dipasang di poros motor,
sensor optik FC-51 dipasang menghadap cakram. Setiap lubang lewat di depan
sensor, satu pulsa masuk ke ESP32 — ESP32 menghitung pulsa tiap detik,
mengubahnya jadi RPM (revolutions per minute), dan menampilkannya di LCD
bersama putaran total dan RPM tertinggi. Kalau RPM melewati 3000, buzzer
berbunyi sebagai peringatan sebelum motor bekerja terlalu berat.

Video penjelasan (60 detik):
https://youtube.com/shorts/TuPF8R_K8Q8

## Komponen

| Bagian | Keterangan |
|---|---|
| ESP32 DevKit | Otak alat |
| Sensor optik FC-51 (modul IR obstacle) | Mendeteksi lubang cakram, output digital aktif LOW |
| Cakram berlubang (10 lubang) | Dipasang di poros motor (1 putaran = 10 pulsa) |
| LCD 16x2 I2C (0x27) | Tampil RPM, putaran total, RPM tertinggi |
| Buzzer aktif HIGH | Bunyi bila RPM di atas 3000 |
| Adaptor USB 5V 2A | Catu daya |

## Wiring

| Dari | Ke |
|---|---|
| FC-51 OUT | ESP32 GPIO27 (interrupt, FALLING) |
| FC-51 VCC | 5V |
| Buzzer + | ESP32 GPIO25 (aktif HIGH) |
| Buzzer - | GND |
| LCD SDA | ESP32 GPIO21 |
| LCD SCL | ESP32 GPIO22 |
| LCD VCC | 5V |
| Semua GND | Digabung |

Skema lengkap: [schematic.png](schematic.png)

## Cara kerja

Cakram berlubang berputar bersama poros motor. Sensor optik FC-51
memancarkan sinar inframerah ke cakram: saat lubang lewat, sinar menembus
dan output sensor turun ke LOW — satu pulsa per lubang. ESP32 menangkap
pulsa itu lewat interrupt (`FALLING`, dengan jeda minimum 1 ms untuk
mengabaikan pantulan dan noise), lalu tiap 1 detik menghitung:

```
RPM = pulsa per detik x 60 / jumlah lubang per putaran
```

Putaran total dijumlahkan dari semua pulsa sejak alat dinyalakan, dan RPM
tertinggi disimpan selama alat menyala. LED bawaan board (GPIO2) berkedip
singkat setiap ada pulsa baru — berguna untuk memastikan sensor membaca
lubang dengan benar. Begitu RPM melewati 3000, buzzer berbunyi 400 ms
sebagai peringatan.

## Kalibrasi

Hitung jumlah lubang di cakrammu sekali saja, lalu ubah `JUMLAH_LUBANG`
di sketch. Cakram 10 lubang berarti 10 pulsa per putaran penuh — rumusnya
tetap sama untuk cakram berapa pun lubangnya.

Contoh angka: motor berputar 50 kali per detik dengan cakram 10 lubang
berarti 500 pulsa per detik, alias 500 x 60 / 10 = 3000 RPM. Batas ukur
alat ini sekitar 6000 RPM (jeda minimum pulsa 1 ms).

## Konfigurasi di sketch

| Konstanta | Nilai bawaan | Arti |
|---|---|---|
| `PIN_SENSOR_OPTIK` | 27 | Pin interrupt sensor FC-51 |
| `PIN_BUZZER` | 25 | Buzzer aktif HIGH |
| `JUMLAH_LUBANG` | 10 | Lubang per putaran cakram |
| `BATAS_RPM_ALARM` | 3000 | Buzzer bunyi bila RPM di atas ini |
| `PERIODE_HITUNG_MS` | 1000 | RPM dihitung tiap 1 detik |
| `JEDA_MIN_PULSA_US` | 1000 | Abaikan pulsa lebih cepat dari 1 ms |
| `ALAMAT_LCD` | 0x27 | Alamat I2C LCD |

## Compile (terverifikasi)

```
arduino-cli 1.6.0, ESP32 core 4.0.0, board esp32:esp32:esp32
Sketch uses 319169 bytes (24%) of program storage space. Maximum is 1310720 bytes.
Global variables use 25144 bytes (7%) of dynamic memory. Maximum is 327680 bytes.
```

Library yang dibutuhkan: `LiquidCrystal_I2C` 1.1.2 (ada di folder `libraries/`).

## Lisensi

MIT — lihat [LICENSE](LICENSE).
