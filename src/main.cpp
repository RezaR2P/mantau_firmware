#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <TinyGPSPlus.h>
#include <ArduinoJson.h>
#include "config.h"

TinyGPSPlus gps;
HardwareSerial gpsSerial(2);

unsigned long lastSend = 0;
unsigned long lastWifiAttempt = 0;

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

void sendLocation() {
  // Waktu dari GPS sudah dalam UTC (format ISO 8601)
  char timestamp[25];
  snprintf(timestamp, sizeof(timestamp), "%04d-%02d-%02dT%02d:%02d:%02dZ",
           gps.date.year(), gps.date.month(), gps.date.day(),
           gps.time.hour(), gps.time.minute(), gps.time.second());

  JsonDocument doc;
  doc["latitude"] = gps.location.lat();
  doc["longitude"] = gps.location.lng();
  if (gps.speed.isValid()) doc["speed_kmh"] = gps.speed.kmph();
  // Arah tidak akurat saat diam, jadi hanya dikirim saat bergerak
  if (gps.course.isValid() && gps.speed.kmph() > 3) doc["heading"] = gps.course.deg();
  doc["recorded_at"] = timestamp;

  String body;
  serializeJson(doc, body);

  HTTPClient http;
  http.setConnectTimeout(3000);
  http.setTimeout(3000);
  if (!http.begin(API_URL)) {
    Serial.println("URL API tidak valid");
    return;
  }
  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-Device-Serial", DEVICE_SERIAL);
  http.addHeader("X-Device-Key", DEVICE_KEY);

  int code = http.POST(body);
  if (code == 201) {
    Serial.println("Terkirim: " + body);
  } else if (code > 0) {
    Serial.printf("Ditolak server, HTTP %d\n", code);
  } else {
    Serial.printf("Gagal terhubung: %s\n", http.errorToString(code).c_str());
  }
  http.end();
}

void setup() {
  Serial.begin(115200);
  gpsSerial.setRxBufferSize(1024);   // cadangan selama proses HTTP berjalan
  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
  connectWifi();
}

void loop() {
  while (gpsSerial.available()) {
    gps.encode(gpsSerial.read());
  }

  if (millis() - lastSend < SEND_INTERVAL_MS) return;
  lastSend = millis();

  if (gps.charsProcessed() < 10) {
    Serial.println("Tidak ada data dari GPS. Periksa kabel dan baud rate.");
  } else if (!hasFreshFix()) {
    Serial.printf("Menunggu sinyal satelit... (satelit: %u)\n",
                  (unsigned)gps.satellites.value());
  } else if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi belum terhubung");
    if (millis() - lastWifiAttempt > 15000) {
      WiFi.disconnect();
      connectWifi();
    }
  } else {
    sendLocation();
  }
}
