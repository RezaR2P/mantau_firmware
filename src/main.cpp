#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <TinyGPSPlus.h>
#include <ArduinoJson.h>
#include <sys/time.h>
#include <time.h>
#include "config.h"
#include "display.h"

// Sertifikat root untuk HTTPS dibuat oleh scripts/make-root-ca.sh
#if __has_include("root_ca.h")
#include "root_ca.h"
#define HAS_ROOT_CA 1
#else
#define HAS_ROOT_CA 0
#endif

#ifndef SEND_INTERVAL_MS
#define SEND_INTERVAL_MS 5000
#endif
#ifndef IDLE_INTERVAL_MS
#define IDLE_INTERVAL_MS 60000
#endif
#ifndef MOVING_SPEED_KMH
#define MOVING_SPEED_KMH 3
#endif
#ifndef MIN_MOVE_METERS
#define MIN_MOVE_METERS 30
#endif
#ifndef LOCAL_UTC_OFFSET_H
#define LOCAL_UTC_OFFSET_H 7   // jam di layar: WIB
#endif

// Jabat tangan TLS memakan beberapa detik, jauh lebih lama dari HTTP biasa
const uint32_t HTTP_TIMEOUT_MS = 10000;
// Jam sistem diselaraskan dari GPS agar masa berlaku sertifikat bisa diperiksa
const unsigned long CLOCK_RESYNC_MS = 6UL * 60 * 60 * 1000;
// Layar disegar ulang tiap setengah detik (satu gambar penuh makan sekitar 25 ms)
const unsigned long DISPLAY_INTERVAL_MS = 500;

TinyGPSPlus gps;
HardwareSerial gpsSerial(2);
WiFiClientSecure secureClient;

unsigned long lastSend = 0;
unsigned long lastWifiAttempt = 0;
unsigned long lastClockSync = 0;
bool clockSynced = false;

// Posisi terakhir yang berhasil dikirim, untuk menilai apakah kendaraan berpindah
bool hasLastSent = false;
double lastSentLat = 0;
double lastSentLng = 0;
bool wasMoving = false;

// Keadaan yang hanya dipakai untuk ditampilkan di layar
unsigned long lastDisplay = 0;
unsigned long lastFixAt = 0;      // terakhir kali posisi GPS masih baru
unsigned long lastOkAt = 0;
bool everSent = false;
bool sendingNow = false;
int lastCode = 0;                 // 0 belum mencoba, 201 sukses, >0 HTTP lain, <0 gagal koneksi
uint32_t sentCount = 0;

bool useTls() {
  return strncmp(API_URL, "https://", 8) == 0;
}

void connectWifi() {
  Serial.printf("Menghubungkan ke WiFi %s\n", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  lastWifiAttempt = millis();
}

// Data dikirim hanya jika posisi dan waktu GPS masih baru
bool hasFreshFix() {
  return gps.location.isValid() && gps.location.age() < 2000 &&
         gps.date.isValid() && gps.date.year() >= 2026 &&
         gps.time.isValid() && gps.time.age() < 2000;
}

// Waktu GPS (UTC) menjadi jam sistem. Tanpa ini ESP32 mengira tahun 1970 dan
// semua sertifikat TLS ditolak sebagai belum berlaku.
void syncClockFromGps() {
  struct tm t = {};
  t.tm_year = gps.date.year() - 1900;
  t.tm_mon = gps.date.month() - 1;
  t.tm_mday = gps.date.day();
  t.tm_hour = gps.time.hour();
  t.tm_min = gps.time.minute();
  t.tm_sec = gps.time.second();

  setenv("TZ", "UTC0", 1);
  tzset();
  struct timeval tv = {mktime(&t), 0};
  settimeofday(&tv, nullptr);

  clockSynced = true;
  lastClockSync = millis();
  Serial.println("Jam sistem diselaraskan dari GPS");
}

bool isMoving() {
  if (gps.speed.isValid() && gps.speed.kmph() >= MOVING_SPEED_KMH) return true;
  if (!hasLastSent) return false;
  // Bergerak pelan tetap terhitung bila sudah berpindah cukup jauh
  return TinyGPSPlus::distanceBetween(gps.location.lat(), gps.location.lng(),
                                      lastSentLat, lastSentLng) >= MIN_MOVE_METERS;
}

// Sambung ulang WiFi bila terputus, tidak bergantung pada ada tidaknya sinyal GPS
void maintainWifi() {
  if (WiFi.status() != WL_CONNECTED && millis() - lastWifiAttempt > 15000) {
    WiFi.disconnect();
    connectWifi();
  }
}

void refreshDisplay(bool force) {
  if (!force && millis() - lastDisplay < DISPLAY_INTERVAL_MS) return;
  lastDisplay = millis();

  const bool fix = hasFreshFix();
  if (fix) lastFixAt = millis();

  StatusSnapshot s = {};
  s.serial = DEVICE_SERIAL;

  switch (WiFi.status()) {
    case WL_CONNECTED:       s.wifi = WifiState::Connected; break;
    case WL_NO_SSID_AVAIL:   s.wifi = WifiState::NoSsid; break;
    case WL_CONNECT_FAILED:  s.wifi = WifiState::BadPassword; break;
    default:                 s.wifi = WifiState::Searching; break;
  }
  s.wifiRssi = (s.wifi == WifiState::Connected) ? WiFi.RSSI() : 0;

  s.gpsHasData = gps.charsProcessed() >= 10;
  s.gpsFix = fix;
  s.satellites = gps.satellites.isValid() ? (uint8_t)gps.satellites.value() : 0;
  s.gpsWaitSec = (millis() - lastFixAt) / 1000;

  s.sending = sendingNow;
  s.lastCode = lastCode;
  s.everSent = everSent;
  s.secSinceOk = everSent ? (millis() - lastOkAt) / 1000 : 0;
  s.sentCount = sentCount;

  s.moving = fix && isMoving();
  s.speedKmh = gps.speed.isValid() ? (int)(gps.speed.kmph() + 0.5) : 0;

  if (gps.time.isValid() && gps.time.age() < 5000) {
    s.hasClock = true;
    s.hour = (gps.time.hour() + LOCAL_UTC_OFFSET_H) % 24;
    s.minute = gps.time.minute();
  }

  displayShow(s, (millis() / 500) % 2 == 0);
}

bool sendLocation(bool moving) {
  // Waktu dari GPS sudah dalam UTC (format ISO 8601)
  char timestamp[25];
  snprintf(timestamp, sizeof(timestamp), "%04d-%02d-%02dT%02d:%02d:%02dZ",
           gps.date.year(), gps.date.month(), gps.date.day(),
           gps.time.hour(), gps.time.minute(), gps.time.second());

  JsonDocument doc;
  doc["latitude"] = gps.location.lat();
  doc["longitude"] = gps.location.lng();
  // Saat diam, GPS tetap melaporkan kecepatan kecil karena derau.
  // Dikirim 0 supaya server tidak menganggap kendaraan sedang bergerak.
  if (gps.speed.isValid()) doc["speed_kmh"] = moving ? gps.speed.kmph() : 0.0;
  // Arah tidak akurat saat diam, jadi hanya dikirim saat bergerak
  if (moving && gps.course.isValid() && gps.speed.kmph() > MOVING_SPEED_KMH) {
    doc["heading"] = gps.course.deg();
  }
  doc["recorded_at"] = timestamp;

  String body;
  serializeJson(doc, body);

  HTTPClient http;
  http.setConnectTimeout(HTTP_TIMEOUT_MS);
  http.setTimeout(HTTP_TIMEOUT_MS);
  http.setReuse(true);  // satu koneksi TLS dipakai berulang selama server mengizinkan

  bool began;
  if (useTls()) {
    began = http.begin(secureClient, API_URL);
  } else {
    began = http.begin(API_URL);
  }
  if (!began) {
    Serial.println("URL API tidak valid");
    return false;
  }
  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-Device-Serial", DEVICE_SERIAL);
  http.addHeader("X-Device-Key", DEVICE_KEY);

  // Jabat tangan TLS bisa memakan beberapa detik; tampilkan dulu "Mengirim..."
  sendingNow = true;
  refreshDisplay(true);
  int code = http.POST(body);
  sendingNow = false;
  lastCode = code;
  bool ok = code == 201;
  if (ok) {
    everSent = true;
    lastOkAt = millis();
    sentCount++;
    Serial.println("Terkirim: " + body);
  } else if (code > 0) {
    Serial.printf("Ditolak server, HTTP %d\n", code);
  } else {
    Serial.printf("Gagal terhubung: %s\n", http.errorToString(code).c_str());
  }
  http.end();
  return ok;
}

void setup() {
  Serial.begin(115200);
  displayBegin();
  displaySplash("MANTAU", DEVICE_SERIAL);
  gpsSerial.setRxBufferSize(1024);   // cadangan selama proses HTTP berjalan
  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);

  if (useTls()) {
#if HAS_ROOT_CA
    secureClient.setCACert(ROOT_CA);
#else
    Serial.println("API_URL memakai HTTPS tetapi include/root_ca.h belum ada.");
    Serial.println("Jalankan scripts/make-root-ca.sh lalu flash ulang.");
#endif
  }
  connectWifi();
  delay(1200);  // beri waktu membaca layar pembuka
  refreshDisplay(true);
}

void loop() {
  while (gpsSerial.available()) {
    gps.encode(gpsSerial.read());
  }
  maintainWifi();
  refreshDisplay(false);

  // Kendaraan bergerak dikirim sering; saat diam cukup sesekali sebagai tanda hidup
  const unsigned long elapsed = millis() - lastSend;
  const unsigned long interval =
      (hasLastSent && !wasMoving) ? IDLE_INTERVAL_MS : SEND_INTERVAL_MS;
  bool due = elapsed >= interval;

  // Mulai bergerak atau berhenti langsung dikirim, tanpa menunggu jeda diam
  if (!due && hasLastSent && elapsed >= SEND_INTERVAL_MS && hasFreshFix() &&
      isMoving() != wasMoving) {
    due = true;
  }
  if (!due) return;
  lastSend = millis();

  if (gps.charsProcessed() < 10) {
    Serial.println("Tidak ada data dari GPS. Periksa kabel dan baud rate.");
  } else if (!hasFreshFix()) {
    Serial.printf("Menunggu sinyal satelit... (satelit: %u)\n",
                  (unsigned)gps.satellites.value());
  } else if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi belum terhubung");
  } else {
    if (useTls() && (!clockSynced || millis() - lastClockSync > CLOCK_RESYNC_MS)) {
      syncClockFromGps();
    }
    bool moving = isMoving();
    if (sendLocation(moving)) {
      hasLastSent = true;
      lastSentLat = gps.location.lat();
      lastSentLng = gps.location.lng();
      wasMoving = moving;
    }
  }
}
