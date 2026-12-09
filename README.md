# ⏰ Paparan Jam, Ramalan Cuaca & Kalendar Hijrah Guna OLED

Projek Arduino yang memaparkan masa, ramalan cuaca dan tarikh Hijrah pada skrin OLED. Tekan push button untuk tukar antara page paparan.

## ✨ Ciri-ciri

- Paparan jam masa nyata
- Ramalan cuaca terkini
- Kalendar Hijrah
- Tekan push button untuk tukar page paparan
- Paparan pada skrin OLED

## 🔧 Komponen

| Komponen | Kuantiti |
|----------|----------|
| [Board, contoh: ESP32 / ESP8266] | 1 |
| [OLED, contoh: SSD1306 0.96" I2C] | 1 |
| Push button | 1 |
| Wayar jumper | Secukupnya |
| Kabel USB | 1 |

## 🔌 Sambungan Wayar

| Komponen | Board |
|----------|-------|
| OLED VCC | 3.3V |
| OLED GND | GND |
| OLED SDA | [pin SDA] |
| OLED SCL | [pin SCL] |
| Push button (kaki 1) | [pin GPIO, contoh: D5] |
| Push button (kaki 2) | GND |

> Sambungan button ini menggunakan `INPUT_PULLUP`, jadi tak perlu resistor luaran.

## 📚 Library Diperlukan

Pasang melalui Arduino IDE (Sketch > Include Library > Manage Libraries):

- Adafruit SSD1306
- Adafruit GFX
- [WiFi / HTTPClient / ArduinoJson / NTPClient, ikut kod kau]

## 🚀 Cara Guna

1. Clone atau muat turun repository ini.
2. Buka fail `.ino` dalam Arduino IDE.
3. Salin `arduino_secrets.example.h` kepada `arduino_secrets.h`, kemudian isi maklumat WiFi dan API key kau.
4. Pilih board dan port yang betul.
5. Klik **Upload**.
6. Tekan push button untuk tukar antara page jam, cuaca dan kalendar Hijrah.

## 🌦️ API Cuaca

Projek ini guna [nama API, contoh: OpenWeatherMap]. Daftar untuk dapatkan API key percuma di laman web mereka.

## 📸 Gambar

![Hasil projek](gambar/hasil.jpg)

## 👤 Pembuat

[Beyyyy1](https://github.com/Beyyyy1)
