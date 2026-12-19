#include "oled_status.h"

#include "config.h"

// Bawaan sesuai kabel prototype Reza; config.h lama tanpa baris OLED
// tetap bisa dipakai. Timpa di config.h bila pin/alamat berbeda.
#ifndef ENABLE_OLED
#define ENABLE_OLED 1
#endif
#ifndef OLED_SDA_PIN
#define OLED_SDA_PIN 21
#endif
#ifndef OLED_SCL_PIN
#define OLED_SCL_PIN 22
#endif
#ifndef OLED_I2C_ADDR
#define OLED_I2C_ADDR 0x3C
#endif

#if ENABLE_OLED
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>

static Adafruit_SSD1306 display(128, 64, &Wire, -1);
// Redraw paling sering segini; transfer frame I2C ~beberapa ms,
// cukup untuk status tanpa mengganggu pembacaan GPS.
static const unsigned long DRAW_INTERVAL_MS = 750;
#endif

bool OledDisplay::begin() {
#if ENABLE_OLED
  Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN);
  // Deteksi dulu di bus: begin() SSD1306 tanpa modul bisa tampak
  // berhasil, jadi pastikan alamatnya menjawab.
  Wire.beginTransmission(OLED_I2C_ADDR);
  if (Wire.endTransmission() != 0) {
    Serial.printf("OLED tidak terdeteksi di 0x%02X (SDA %d, SCL %d), lanjut tanpa layar\n",
                  OLED_I2C_ADDR, OLED_SDA_PIN, OLED_SCL_PIN);
    present = false;
    return false;
  }
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDR)) {
    Serial.println("OLED terdeteksi tapi gagal diinisialisasi, lanjut tanpa layar");
    present = false;
    return false;
  }
  present = true;
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("MANTAU");
  display.println("Memulai...");
  display.display();
  Serial.println("OLED SSD1306 siap");
  return true;
#else
  Serial.println("OLED dimatikan (ENABLE_OLED 0)");
  present = false;
  return false;
#endif
}

void OledDisplay::update(const OledStatus& s) {
#if ENABLE_OLED
  if (!present) return;
  const unsigned long now = millis();
  if (now - lastDraw < DRAW_INTERVAL_MS) return;

  // Susun isi layar sebagai teks dulu: hanya gambar ulang bila berubah.
  // Gaya instrumen: label pendek, nilai rata kiri, tanpa hiasan.
  char frame[256];
  char speedLine[24];
  if (s.hasSpeed) {
    snprintf(speedLine, sizeof(speedLine), "Kecepatan %.1f km/j", s.speedKmh);
  } else {
    snprintf(speedLine, sizeof(speedLine), "Kecepatan -");
  }
  snprintf(frame, sizeof(frame),
           "MANTAU %s\n"
           "WiFi %s\n"
           "%s\n"
           "%s\n"
           "%s\n"
           "Kirim %s %s\n"
           "Antrian %u titik",
           s.serial,
           s.wifiConnected ? s.wifiSsid : "mencari...",
           s.wifiConnected ? s.wifiIp : "-",
           s.gpsFix ? "GPS fix" : "Menunggu satelit",
           speedLine,
           s.lastSend, s.lastSendTime,
           (unsigned)s.queueSize);
  // Jumlah satelit ikut dibandingkan supaya angka menunggu ikut bergerak
  char satLine[24];
  snprintf(satLine, sizeof(satLine), "Satelit %u", s.satellites);
  strncat(frame, "\n", sizeof(frame) - strlen(frame) - 1);
  strncat(frame, satLine, sizeof(frame) - strlen(frame) - 1);

  if (strcmp(frame, lastFrame) == 0) return;
  strncpy(lastFrame, frame, sizeof(lastFrame) - 1);
  lastFrame[sizeof(lastFrame) - 1] = '\0';
  lastDraw = now;

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println(frame);
  display.display();
#else
  (void)s;
#endif
}
