// Jam NTP berbilang halaman + ramalan cuaca - ESP32 + OLED SSD1306 128x64 (I2C)
// Tekan butang untuk tukar halaman:
//   0 = Jam budak introvert
//   1 = Ramalan cuaca (Open-Meteo, percuma, tanpa API key)
//   2 = Kalendar Islam (tarikh Hijrah anggaran)
// Library: Adafruit SSD1306 + Adafruit GFX + ArduinoJson (versi 7.x)

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ====== UBAH DI SINI ======
const char* WIFI_SSID = "ShamrinIsmail_2.4GHz@unifi";
const char* WIFI_PASS = "940308abc";
const long  GMT_OFFSET = 8 * 3600;   // Malaysia GMT+8
const float LAT = 5.8089; // Tanah Merah, Kelantan
const float LON = 102.1471; // Tanah Merah, Kelantan
#define BUTTON_PIN 4                 // satu kaki butang ke GPIO 4, satu lagi ke GND
// ==========================

#define OLED_ADDR 0x3C
#define NUM_PAGES 3
Adafruit_SSD1306 display(128, 64, &Wire, -1);

const char* hari[]  = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
const char* bulan[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                       "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

// ---------- state ----------
int page = 0;
bool btnState = HIGH, lastReading = HIGH;
unsigned long lastDebounce = 0;

unsigned long lastFrame = 0;
unsigned long nextBlink = 3000;
unsigned long blinkEnd  = 0;
int frame = 0;

struct Note { int bx; float y; float speed; };
Note notes[2] = {{121, 16, 0.4}, {122, 4, 0.3}};
const int BOY_X = 108;
const int BOY_Y = 22;

// ---------- data cuaca ----------
struct Weather {
  bool valid = false;
  float temp = 0;
  int hum = 0;
  int code = 0;
  int dCode[3] = {0, 0, 0};
  float dMax[3] = {0, 0, 0};
  float dMin[3] = {0, 0, 0};
  int dRain[3] = {0, 0, 0};
} wx;
unsigned long lastWxTry = 0;

int ri(float v) { return (int)round(v); }

// ---------- butang ----------
void checkButton() {
  bool r = digitalRead(BUTTON_PIN);
  if (r != lastReading) lastDebounce = millis();
  lastReading = r;
  if (millis() - lastDebounce > 40 && r != btnState) {
    btnState = r;
    if (btnState == LOW) page = (page + 1) % NUM_PAGES;
  }
}

// ---------- util ----------
void showMsg(const char* a, const char* b = "") {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 20);
  display.println(a);
  display.println(b);
  display.display();
}

void drawPageDots() {
  int startX = 64 - (NUM_PAGES * 8) / 2 + 4;
  for (int i = 0; i < NUM_PAGES; i++) {
    int x = startX + i * 8;
    if (i == page) display.fillCircle(x, 61, 2, SSD1306_WHITE);
    else display.drawPixel(x, 61, SSD1306_WHITE);
  }
}

// ---------- ambil cuaca dari Open-Meteo ----------
bool fetchWeather() {
  if (WiFi.status() != WL_CONNECTED) return false;

  String url = String("https://api.open-meteo.com/v1/forecast?latitude=") + String(LAT, 4) +
               "&longitude=" + String(LON, 4) +
               "&current=temperature_2m,relative_humidity_2m,weather_code" +
               "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max" +
               "&timezone=auto&forecast_days=3";

  WiFiClientSecure client;
  client.setInsecure();   // data cuaca bukan data sensitif, jadi tak semak sijil
  HTTPClient http;
  http.setTimeout(8000);
  if (!http.begin(client, url)) return false;

  int code = http.GET();
  if (code != 200) { http.end(); return false; }
  String payload = http.getString();
  http.end();

  JsonDocument doc;
  if (deserializeJson(doc, payload)) return false;

  wx.temp = doc["current"]["temperature_2m"] | 0.0f;
  wx.hum  = doc["current"]["relative_humidity_2m"] | 0;
  wx.code = doc["current"]["weather_code"] | 0;
  for (int i = 0; i < 3; i++) {
    wx.dCode[i] = doc["daily"]["weather_code"][i] | 0;
    wx.dMax[i]  = doc["daily"]["temperature_2m_max"][i] | 0.0f;
    wx.dMin[i]  = doc["daily"]["temperature_2m_min"][i] | 0.0f;
    wx.dRain[i] = doc["daily"]["precipitation_probability_max"][i] | 0;
  }
  wx.valid = true;
  return true;
}

void updateWeather() {
  unsigned long now = millis();
  unsigned long interval = wx.valid ? 1800000UL : 60000UL;   // 30 minit / cuba semula 1 minit
  if (lastWxTry == 0 || now - lastWxTry > interval) {
    lastWxTry = now;
    fetchWeather();
  }
}

// kod cuaca WMO -> jenis ikon
// 0 cerah, 1 separa berawan, 2 mendung, 3 hujan, 4 ribut petir, 5 kabus
int wmoKind(int c) {
  if (c == 0) return 0;
  if (c <= 2) return 1;
  if (c == 3) return 2;
  if (c == 45 || c == 48) return 5;
  if ((c >= 51 && c <= 67) || (c >= 80 && c <= 82)) return 3;
  if (c >= 95) return 4;
  return 2;
}

const char* wmoText(int c) {
  if (c == 0) return "Cerah";
  if (c == 1) return "Hampir cerah";
  if (c == 2) return "Sbhg berawan";
  if (c == 3) return "Mendung";
  if (c == 45 || c == 48) return "Berkabus";
  if (c >= 51 && c <= 57) return "Hujan renyai";
  if (c >= 61 && c <= 67) return "Hujan";
  if (c >= 80 && c <= 82) return "Hujan lebat";
  if (c >= 95) return "Ribut petir";
  return "Berawan";
}

// ---------- ikon cuaca ----------
void drawSun(int cx, int cy, int r, int rayLen, float ang) {
  display.fillCircle(cx, cy, r, SSD1306_WHITE);
  for (int i = 0; i < 8; i++) {
    float a = ang + i * PI / 4;
    display.drawLine(cx + cos(a) * (r + 2), cy + sin(a) * (r + 2),
                     cx + cos(a) * (r + 2 + rayLen), cy + sin(a) * (r + 2 + rayLen),
                     SSD1306_WHITE);
  }
}

void cloudParts(int x, int y, float k, int e, uint16_t col) {
  display.fillCircle(x + ri(8 * k),  y + ri(16 * k), ri(6 * k) + e, col);
  display.fillCircle(x + ri(15 * k), y + ri(12 * k), ri(8 * k) + e, col);
  display.fillCircle(x + ri(22 * k), y + ri(17 * k), ri(5 * k) + e, col);
  display.fillRect(x + ri(8 * k) - e, y + ri(16 * k) - e, ri(15 * k) + 2 * e, ri(6 * k) + 2 * e, col);
}

void drawCloud(int x, int y, float k) {
  cloudParts(x, y, k, 1, SSD1306_BLACK);   // garis tepi hitam supaya tak bercantum dengan matahari
  cloudParts(x, y, k, 0, SSD1306_WHITE);
}

void drawWeatherIcon(int x, int y, int s, int kind) {
  float k = s / 28.0;
  bool anim = (s >= 20);
  float ang = anim ? frame * 0.08 : 0;

  switch (kind) {
    case 0:   // cerah
      drawSun(x + ri(14 * k), y + ri(14 * k), max(2, ri(6 * k)), max(1, ri(4 * k)), ang);
      break;
    case 1:   // separa berawan
      drawSun(x + ri(10 * k), y + ri(10 * k), max(2, ri(4 * k)), max(1, ri(3 * k)), ang);
      drawCloud(x + ri(3 * k), y + ri(4 * k), k);
      break;
    case 2:   // mendung
      drawCloud(x, y + ri(2 * k), k);
      break;
    case 3:   // hujan
      drawCloud(x, y - ri(2 * k), k);
      for (int i = 0; i < 3; i++) {
        int dx = x + ri((9 + i * 6) * k);
        int dy = y + ri(22 * k) + (anim ? (frame / 2 + i * 2) % 4 : 0);
        display.drawLine(dx, dy, dx - 1, dy + (anim ? 2 : 1), SSD1306_WHITE);
      }
      break;
    case 4:   // ribut petir
      drawCloud(x, y - ri(2 * k), k);
      if (!anim || frame % 20 < 14) {
        display.fillTriangle(x + ri(16 * k), y + ri(19 * k), x + ri(11 * k), y + ri(24 * k),
                             x + ri(16 * k), y + ri(24 * k), SSD1306_WHITE);
        display.fillTriangle(x + ri(14 * k), y + ri(23 * k), x + ri(19 * k), y + ri(23 * k),
                             x + ri(12 * k), y + ri(28 * k), SSD1306_WHITE);
      }
      break;
    case 5:   // kabus
      drawCloud(x, y - ri(2 * k), k);
      display.drawFastHLine(x + ri(4 * k),  y + ri(23 * k), ri(18 * k), SSD1306_WHITE);
      display.drawFastHLine(x + ri(8 * k),  y + ri(26 * k), ri(18 * k), SSD1306_WHITE);
      break;
  }
}

// ---------- budak introvert ----------
void drawBoy(int cx, int cy, bool blink, int mood) {
  display.drawCircle(cx, cy, 12, SSD1306_WHITE);
  display.fillRect(cx - 14, cy + 1, 29, 14, SSD1306_BLACK);
  display.fillCircle(cx, cy, 10, SSD1306_WHITE);
  display.fillCircle(cx, cy + 2, 8, SSD1306_BLACK);
  display.fillRect(cx - 8, cy - 5, 17, 3, SSD1306_WHITE);
  display.fillTriangle(cx - 8, cy - 3, cx - 1, cy - 3, cx - 6, cy - 1, SSD1306_WHITE);

  int ex = (mood == 1) ? -1 : 0;
  int lx = cx - 5 + ex;
  int rx = cx + 4 + ex;
  if (blink) {
    display.drawFastHLine(lx, cy + 2, 2, SSD1306_WHITE);
    display.drawFastHLine(rx, cy + 2, 2, SSD1306_WHITE);
  } else {
    display.fillRect(lx, cy + 1, 2, 2, SSD1306_WHITE);
    display.fillRect(rx, cy + 1, 2, 2, SSD1306_WHITE);
  }

  display.drawPixel(cx - 7, cy + 5, SSD1306_WHITE);
  display.drawPixel(cx - 5, cy + 5, SSD1306_WHITE);
  display.drawPixel(cx + 5, cy + 5, SSD1306_WHITE);
  display.drawPixel(cx + 7, cy + 5, SSD1306_WHITE);

  if (mood == 2) {
    display.drawPixel(cx - 2, cy + 6, SSD1306_WHITE);
    display.drawFastHLine(cx - 1, cy + 7, 3, SSD1306_WHITE);
    display.drawPixel(cx + 2, cy + 6, SSD1306_WHITE);
  } else {
    display.drawFastHLine(cx - 1, cy + 7, 3, SSD1306_WHITE);
  }

  display.fillRoundRect(cx - 15, cy - 3, 5, 9, 2, SSD1306_WHITE);
  display.fillRoundRect(cx + 11, cy - 3, 5, 9, 2, SSD1306_WHITE);
}

void drawBody(int cx) {
  display.fillRect(cx - 4, 33, 9, 3, SSD1306_WHITE);
  display.fillRoundRect(cx - 12, 35, 24, 17, 5, SSD1306_WHITE);
  display.drawFastVLine(cx - 3, 38, 6, SSD1306_BLACK);
  display.drawFastVLine(cx + 3, 38, 6, SSD1306_BLACK);

  display.drawFastHLine(90, 62, 38, SSD1306_WHITE);

  display.fillRect(94, 48, 18, 14, SSD1306_BLACK);
  display.drawRect(94, 48, 18, 14, SSD1306_WHITE);
  if ((frame / 10) % 2 == 0) display.drawPixel(103, 54, SSD1306_WHITE);

  display.drawRect(121, 54, 5, 8, SSD1306_WHITE);
  display.drawFastVLine(126, 56, 3, SSD1306_WHITE);
  for (int i = 0; i < 3; i++) {
    int sx = 123 + (int)round(sin(frame * 0.25 + i * 1.5) * 1.5);
    int sy = 51 - i * 4;
    display.drawPixel(sx, sy, SSD1306_WHITE);
  }
}

void drawNotes() {
  for (int i = 0; i < 2; i++) {
    notes[i].y -= notes[i].speed;
    if (notes[i].y < -6) notes[i].y = BOY_Y - 6;
    int x = notes[i].bx + (int)(sin(notes[i].y * 0.3) * 2);
    int y = (int)notes[i].y;
    display.fillRect(x, y, 2, 2, SSD1306_WHITE);
    display.drawFastVLine(x + 1, y - 5, 5, SSD1306_WHITE);
    display.drawPixel(x + 2, y - 5, SSD1306_WHITE);
  }
}

void drawThoughtBubble() {
  display.drawRoundRect(72, 36, 20, 11, 3, SSD1306_WHITE);
  int n = (millis() / 350) % 4;
  for (int i = 0; i < n && i < 3; i++) {
    display.fillRect(76 + i * 5, 40, 2, 2, SSD1306_WHITE);
  }
  display.drawPixel(92, 41, SSD1306_WHITE);
  display.drawPixel(94, 42, SSD1306_WHITE);
}

// ---------- halaman 0: jam budak ----------
void drawPageBoy(struct tm &t) {
  if (millis() > nextBlink) {
    blinkEnd = millis() + 150;
    nextBlink = millis() + random(3000, 6000);
  }
  bool blink = millis() < blinkEnd;

  unsigned long phase = millis() % 15000;
  int mood = 0;
  if (phase < 4000) mood = 1;
  else if (phase < 6000) mood = 2;

  char buf[8];
  bool colon = (t.tm_sec % 2 == 0);
  sprintf(buf, "%02d%c%02d", t.tm_hour, colon ? ':' : ' ', t.tm_min);
  display.setTextSize(3);
  display.setCursor(0, 6);
  display.print(buf);

  char dbuf[24];
  sprintf(dbuf, "%s, %02d %s", hari[t.tm_wday], t.tm_mday, bulan[t.tm_mon]);
  display.setTextSize(1);
  display.setCursor(0, 38);
  display.print(dbuf);

  display.drawRect(0, 52, 90, 8, SSD1306_WHITE);
  display.fillRect(2, 54, map(t.tm_sec, 0, 59, 0, 86), 4, SSD1306_WHITE);

  int nod = (sin(frame * 0.3) > 0.5) ? 1 : 0;
  drawBody(BOY_X);
  drawBoy(BOY_X, BOY_Y + nod, blink, mood);
  drawNotes();
  if (phase < 4000) drawThoughtBubble();
}

// ---------- halaman 1: ramalan cuaca ----------
void drawPageWeather() {
  display.setTextSize(1);

  if (!wx.valid) {
    display.setCursor(7, 26);
    display.print("Memuatkan cuaca...");
    drawPageDots();
    return;
  }

  // cuaca semasa
  drawWeatherIcon(2, 2, 28, wmoKind(wx.code));

  display.setTextSize(2);
  display.setCursor(38, 2);
  display.print(ri(wx.temp));
  int cx = display.getCursorX();
  display.drawCircle(cx + 2, 4, 2, SSD1306_WHITE);   // simbol darjah
  display.setCursor(cx + 7, 2);
  display.print("C");

  display.setTextSize(1);
  display.setCursor(38, 21);
  display.print(wmoText(wx.code));
  display.setCursor(38, 30);
  display.print("Lembap ");
  display.print(wx.hum);
  display.print("%");

  display.drawFastHLine(0, 38, 128, SSD1306_WHITE);

  // ramalan esok & lusa
  const char* label[] = {"", "Esok", "Lusa"};
  for (int i = 1; i <= 2; i++) {
    int y = 41 + (i - 1) * 10;
    char row[24];
    sprintf(row, "%s %d-%dC %d%%", label[i], ri(wx.dMin[i]), ri(wx.dMax[i]), wx.dRain[i]);
    display.setCursor(0, y);
    display.print(row);
    drawWeatherIcon(112, y - 1, 10, wmoKind(wx.dCode[i]));
  }

  drawPageDots();
}

// ---------- penukaran Gregorian ke Hijrah (kaedah aritmetik) ----------
// Nota: Ini anggaran kalendar tabular, bukan pengganti takwim rasmi JAKIM.
// Tarikh rasmi Malaysia boleh berbeza sehari kerana penentuan hilal.
const char* bulanHijrah[] = {
  "Muharam", "Safar", "Rabiulawal", "Rabiulakhir",
  "Jamadilawal", "Jamadilakhir", "Rejab", "Syaaban",
  "Ramadan", "Syawal", "Zulkaedah", "Zulhijjah"
};

long gregorianToJD(int year, int month, int day) {
  int a = (14 - month) / 12;
  long y = year + 4800 - a;
  int m = month + 12 * a - 3;
  return day + (153L * m + 2) / 5 + 365L * y + y / 4
         - y / 100 + y / 400 - 32045;
}

void gregorianToHijri(int gy, int gm, int gd,
                      int &hd, int &hm, int &hy) {
  long jd = gregorianToJD(gy, gm, gd);
  long l = jd - 1948440L + 10632L;
  long n = (l - 1) / 10631L;
  l = l - 10631L * n + 354L;

  long j = ((10985L - l) / 5316L) * ((50L * l) / 17719L)
         + (l / 5670L) * ((43L * l) / 15238L);
  l = l - ((30L - j) / 15L) * ((17719L * j) / 50L)
        - (j / 16L) * ((15238L * j) / 43L) + 29L;

  long m = (24L * l) / 709L;
  long d = l - (709L * m) / 24L;
  long y = 30L * n + j - 30L;

  hd = (int)d;
  hm = (int)m;
  hy = (int)y;
}

// ---------- halaman 2: kalendar Hijrah + animasi bulan sabit, bintang & masjid ----------
// CARA GUNA:
// 1. Dalam kod kamu, padam fungsi drawPageHijri() yang lama
//    (dari baris "// ---------- halaman 2: kalendar Islam ----------"
//     sampai kurungan } penutupnya, sebelum "// ---------- setup & loop ----------").
// 2. Tampal SEMUA kod di bawah ini di tempat yang sama.
// 3. gregorianToJD(), gregorianToHijri() dan bulanHijrah[] KEKAL seperti sedia ada.
// Tak perlu ubah apa-apa lagi (switch case 2 masih panggil drawPageHijri(t)).

// bintang 5 bucu (berputar perlahan & berdenyut)
void drawStar5(int cx, int cy, float R, float rot) {
  float r = R * 0.45;
  float px[10], py[10];
  for (int i = 0; i < 10; i++) {
    float a = rot - PI / 2 + i * PI / 5;
    float rad = (i % 2 == 0) ? R : r;
    px[i] = cx + cos(a) * rad;
    py[i] = cy + sin(a) * rad;
  }
  for (int i = 0; i < 10; i++) {
    int j = (i + 1) % 10;
    display.fillTriangle(cx, cy, (int)round(px[i]), (int)round(py[i]),
                         (int)round(px[j]), (int)round(py[j]), SSD1306_WHITE);
  }
}

// bintang kecil berkelip (tanda +)
void drawTwinkle(int x, int y, float phase) {
  float v = sin(frame * 0.12 + phase);
  if (v > 0.6) {
    display.drawFastHLine(x - 2, y, 5, SSD1306_WHITE);
    display.drawFastVLine(x, y - 2, 5, SSD1306_WHITE);
  } else if (v > 0) {
    display.drawFastHLine(x - 1, y, 3, SSD1306_WHITE);
    display.drawFastVLine(x, y - 1, 3, SSD1306_WHITE);
  } else if (v > -0.5) {
    display.drawPixel(x, y, SSD1306_WHITE);
  }
}

// bulan sabit (bukaan menghadap kanan atas)
void drawCrescent(int cx, int cy) {
  display.fillCircle(cx, cy, 14, SSD1306_WHITE);
  display.fillCircle(cx + 6, cy - 5, 12, SSD1306_BLACK);
}

// siluet masjid di penjuru kanan bawah (x0 = tepi kiri, lebar 32px)
void drawMosque(int x0) {
  // bangunan + kubah
  display.fillRect(x0 + 6, 57, 20, 7, SSD1306_WHITE);
  display.fillCircle(x0 + 16, 57, 8, SSD1306_WHITE);
  display.drawFastVLine(x0 + 16, 45, 4, SSD1306_WHITE);   // hujung kubah
  display.drawPixel(x0 + 16, 44, SSD1306_WHITE);

  // menara kiri & kanan
  display.fillRect(x0, 48, 5, 16, SSD1306_WHITE);
  display.fillTriangle(x0, 48, x0 + 4, 48, x0 + 2, 43, SSD1306_WHITE);
  display.fillRect(x0 + 27, 48, 5, 16, SSD1306_WHITE);
  display.fillTriangle(x0 + 27, 48, x0 + 31, 48, x0 + 29, 43, SSD1306_WHITE);

  // tingkap & pintu (gelap)
  display.fillRect(x0 + 10, 60, 2, 3, SSD1306_BLACK);
  display.fillRect(x0 + 21, 60, 2, 3, SSD1306_BLACK);
  display.fillRect(x0 + 15, 60, 3, 4, SSD1306_BLACK);
  display.drawPixel(x0 + 2, 53, SSD1306_BLACK);
  display.drawPixel(x0 + 29, 53, SSD1306_BLACK);
}

// bintang jatuh, muncul setiap 9 saat
void drawShootingStar() {
  unsigned long ph = millis() % 9000;
  if (ph < 700) {
    float p = ph / 700.0;
    int hx = 127 - (int)(p * 50);
    int hy = 2 + (int)(p * 5);
    display.drawLine(hx, hy, hx + 9, hy - 2, SSD1306_WHITE);
    display.drawPixel(hx, hy + 1, SSD1306_WHITE);
  }
}

void drawPageHijri(struct tm &t) {
  int hd, hm, hy;
  gregorianToHijri(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, hd, hm, hy);
  if (hm < 1 || hm > 12) hm = 1;

  // ----- teks (kiri) -----
  display.setTextSize(3);
  display.setCursor(0, 2);
  display.print(hd);

  display.setTextSize(1);
  display.setCursor(42, 4);
  display.print(hari[t.tm_wday]);
  display.setCursor(42, 15);
  display.print("Hijrah");

  display.setCursor(0, 28);
  display.print(bulanHijrah[hm - 1]);

  display.setCursor(0, 39);
  display.print("Tahun ");
  display.print(hy);
  display.print("H");

  char gbuf[16];
  sprintf(gbuf, "%02d %s %d", t.tm_mday, bulan[t.tm_mon], t.tm_year + 1900);
  display.setCursor(0, 50);
  display.print(gbuf);

  // ----- animasi (kanan) -----
  int bob = (int)round(sin(frame * 0.08) * 2);   // bulan sabit terapung perlahan
  drawCrescent(102, 22 + bob);
  drawStar5(119, 11 + bob, 4.5 + sin(frame * 0.15) * 0.7, frame * 0.03);

  const int   sx[] = {79, 83, 125, 123, 80};
  const int   sy[] = {5, 24, 24, 37, 38};
  const float sp[] = {0.0, 1.3, 2.6, 3.9, 5.2};
  for (int i = 0; i < 5; i++) drawTwinkle(sx[i], sy[i], sp[i]);

  drawMosque(92);
  drawShootingStar();

  drawPageDots();
}

// ---------- setup & loop ----------
void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  Wire.begin();
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("OLED tak jumpa!");
    while (true);
  }

  showMsg("Connecting WiFi...", WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) delay(300);

  if (WiFi.status() != WL_CONNECTED) {
    showMsg("WiFi gagal!", "Semak nama & password");
    while (true);
  }

  showMsg("WiFi OK!", "Sync masa...");
  configTime(GMT_OFFSET, 0, "pool.ntp.org", "time.google.com");

  struct tm t;
  while (!getLocalTime(&t, 1000)) Serial.println("Tunggu NTP...");

  showMsg("Ambil data cuaca...");
  updateWeather();
}

void loop() {
  checkButton();

  if (millis() - lastFrame < 50) return;   // ~20 FPS
  lastFrame = millis();
  frame++;

  struct tm t;
  if (!getLocalTime(&t, 0)) return;

  updateWeather();   // refresh setiap 30 minit

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  switch (page) {
    case 0: drawPageBoy(t);     break;
    case 1: drawPageWeather();  break;
    case 2: drawPageHijri(t);    break;
  }

  display.display();
}
