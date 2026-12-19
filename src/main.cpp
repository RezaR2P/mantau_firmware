#include <Arduino.h>
#include <TinyGPSPlus.h>
#include <WiFi.h>
#include <sys/time.h>
#include <time.h>
#include "config.h"
#include "offline_queue.h"
#include "oled_status.h"
#include "transport.h"
#include "transport_wifi.h"
// Nanti saat modul SIM800 ada: ganti WifiTransport menjadi GsmTransport
// (atau gabungan keduanya) tanpa mengubah logika di bawah.
// #include "transport_gsm.h"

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
#ifndef QUEUE_FLUSH_BATCH
#define QUEUE_FLUSH_BATCH 20
#endif

// Jam sistem diselaraskan dari GPS agar masa berlaku sertifikat bisa diperiksa
const unsigned long CLOCK_RESYNC_MS = 6UL * 60 * 60 * 1000;

TinyGPSPlus gps;
HardwareSerial gpsSerial(2);
WifiTransport transport;
OfflineQueue queue;
OledDisplay oled;
bool hasFreshFix();  // didefinisikan di bawah

// Hasil kirim terakhir untuk layar status OLED
const char* lastSendResult = "-";
char lastSendTime[9] = "";

void noteSendResult(const char* result) {
  lastSendResult = result;
  if (gps.time.isValid()) {
    snprintf(lastSendTime, sizeof(lastSendTime), "%02d:%02d:%02d",
             gps.time.hour(), gps.time.minute(), gps.time.second());
  }
}

// Perbarui OLED dari keadaan sekarang. Dipanggil tiap loop; modul OLED
// sendiri yang membatasi frekuensi gambar dan melewati isi yang sama.
void updateOled() {
  OledStatus s;
  s.serial = DEVICE_SERIAL;
  s.wifiConnected = WiFi.status() == WL_CONNECTED;
  s.wifiSsid = WIFI_SSID;
  if (s.wifiConnected) {
    strncpy(s.wifiIp, WiFi.localIP().toString().c_str(), sizeof(s.wifiIp) - 1);
  }
  s.gpsFix = hasFreshFix();
  s.satellites = (unsigned)gps.satellites.value();
  if (s.gpsFix && gps.speed.isValid()) {
    s.hasSpeed = true;
    s.speedKmh = gps.speed.kmph();
  }
  s.lastSend = lastSendResult;
  strncpy(s.lastSendTime, lastSendTime, sizeof(s.lastSendTime) - 1);
  s.queueSize = queue.size();
  oled.update(s);
}

unsigned long lastSend = 0;
unsigned long lastClockSync = 0;
bool clockSynced = false;

// Posisi terakhir yang berhasil dikirim, untuk menilai apakah kendaraan berpindah
bool hasLastSent = false;
double lastSentLat = 0;
double lastSentLng = 0;
bool wasMoving = false;

bool useTls() {
  return strncmp(API_URL, "https://", 8) == 0;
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

LocationPoint currentPoint(bool moving) {
  LocationPoint point;
  point.latitude = gps.location.lat();
  point.longitude = gps.location.lng();
  // Saat diam, GPS tetap melaporkan kecepatan kecil karena derau.
  // Dikirim 0 supaya server tidak menganggap kendaraan sedang bergerak.
  if (gps.speed.isValid()) {
    point.hasSpeed = true;
    point.speedKmh = moving ? gps.speed.kmph() : 0.0;
  }
  // Arah tidak akurat saat diam, jadi hanya dikirim saat bergerak
  if (moving && gps.course.isValid() && gps.speed.kmph() > MOVING_SPEED_KMH) {
    point.hasHeading = true;
    point.heading = gps.course.deg();
  }
  // Waktu dari GPS sudah dalam UTC (format ISO 8601)
  snprintf(point.recordedAt, sizeof(point.recordedAt), "%04d-%02d-%02dT%02d:%02d:%02dZ",
           gps.date.year(), gps.date.month(), gps.date.day(),
           gps.time.hour(), gps.time.minute(), gps.time.second());
  return point;
}

// Kirim sebagian antrian offline, berurutan dari yang tertua. Satu batch per
// siklus kirim supaya loop tidak tertahan lama; sisanya menyusul siklus berikut.
void flushQueue() {
  if (queue.size() == 0) return;
  LocationPoint batch[QUEUE_FLUSH_BATCH];
  size_t n = queue.peek(batch, QUEUE_FLUSH_BATCH);
  if (n == 0) return;
  if (transport.sendBatch(batch, n)) {
    queue.drop(n);
    Serial.printf("Antrian terkirim %u titik, sisa %u\n", (unsigned)n, (unsigned)queue.size());
  }
}

void setup() {
  Serial.begin(115200);
  gpsSerial.setRxBufferSize(1024);   // cadangan selama proses HTTP berjalan
  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);

  oled.begin();  // opsional: tidak terdeteksi pun firmware tetap jalan
  queue.begin();
  transport.begin();
}

void loop() {
  while (gpsSerial.available()) {
    gps.encode(gpsSerial.read());
  }
  updateOled();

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
    return;
  }
  if (!hasFreshFix()) {
    Serial.printf("Menunggu sinyal satelit... (satelit: %u)\n",
                  (unsigned)gps.satellites.value());
    return;
  }

  bool moving = isMoving();
  LocationPoint point = currentPoint(moving);

  // Posisi terakhir yang tercatat (terkirim atau masuk antrian) menentukan
  // jeda adaptif berikutnya, termasuk selama offline
  auto markRecorded = [&]() {
    hasLastSent = true;
    lastSentLat = point.latitude;
    lastSentLng = point.longitude;
    wasMoving = moving;
  };

  if (!transport.ready()) {
    // Offline: titik disimpan, bukan dibuang
    if (queue.push(point)) {
      markRecorded();
      noteSendResult("Antri");
      Serial.printf("Offline, titik masuk antrian (%u)\n", (unsigned)queue.size());
    } else {
      Serial.println("Offline dan antrian tidak tersedia, titik hilang");
    }
    return;
  }

  if (useTls() && (!clockSynced || millis() - lastClockSync > CLOCK_RESYNC_MS)) {
    syncClockFromGps();
  }

  // Antrian lama dikirim dulu supaya urutan rute di server tetap runtut,
  // baru titik sekarang. Server menolak duplikat recorded_at, jadi kiriman
  // ulang setelah putus di tengah jalan aman.
  flushQueue();

  if (transport.send(point)) {
    markRecorded();
    noteSendResult("OK");
  } else if (queue.push(point)) {
    markRecorded();
    noteSendResult("Gagal");
    Serial.printf("Gagal kirim, titik masuk antrian (%u)\n", (unsigned)queue.size());
  }
}
