#include "transport_wifi.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

#include "config.h"

// Sertifikat root untuk HTTPS dibuat oleh scripts/make-root-ca.sh
#if __has_include("root_ca.h")
#include "root_ca.h"
#define HAS_ROOT_CA 1
#else
#define HAS_ROOT_CA 0
#endif

// Jabat tangan TLS memakan beberapa detik, jauh lebih lama dari HTTP biasa
static const uint32_t HTTP_TIMEOUT_MS = 10000;

static WiFiClientSecure secureClient;
static unsigned long lastWifiAttempt = 0;

static bool useTls() { return strncmp(API_URL, "https://", 8) == 0; }

static void connectWifi() {
  Serial.printf("Menghubungkan ke WiFi %s\n", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  lastWifiAttempt = millis();
}

void WifiTransport::begin() {
  if (useTls()) {
#if HAS_ROOT_CA
    secureClient.setCACert(ROOT_CA);
#else
    Serial.println("API_URL memakai HTTPS tetapi include/root_ca.h belum ada.");
    Serial.println("Jalankan scripts/make-root-ca.sh lalu flash ulang.");
#endif
  }
  connectWifi();
}

bool WifiTransport::ready() {
  if (WiFi.status() == WL_CONNECTED) return true;
  // Coba sambung ulang berkala, tidak menunggu fix GPS
  if (millis() - lastWifiAttempt > 15000) {
    WiFi.disconnect();
    connectWifi();
  }
  return false;
}

static void pointToJson(const LocationPoint& point, JsonObject obj) {
  obj["latitude"] = point.latitude;
  obj["longitude"] = point.longitude;
  if (point.hasSpeed) obj["speed_kmh"] = point.speedKmh;
  if (point.hasHeading) obj["heading"] = point.heading;
  obj["recorded_at"] = point.recordedAt;
}

bool WifiTransport::post(const String& url, const String& body) {
  HTTPClient http;
  http.setConnectTimeout(HTTP_TIMEOUT_MS);
  http.setTimeout(HTTP_TIMEOUT_MS);
  http.setReuse(true);  // satu koneksi TLS dipakai berulang selama server mengizinkan

  bool began = useTls() ? http.begin(secureClient, url) : http.begin(url);
  if (!began) {
    Serial.println("URL API tidak valid");
    return false;
  }
  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-Device-Serial", DEVICE_SERIAL);
  http.addHeader("X-Device-Key", DEVICE_KEY);

  int code = http.POST(body);
  bool ok = code == 201;
  if (ok) {
    Serial.println("Terkirim: " + body);
  } else if (code > 0) {
    Serial.printf("Ditolak server, HTTP %d\n", code);
  } else {
    Serial.printf("Gagal terhubung: %s\n", http.errorToString(code).c_str());
  }
  http.end();
  return ok;
}

bool WifiTransport::send(const LocationPoint& point) {
  JsonDocument doc;
  pointToJson(point, doc.to<JsonObject>());
  String body;
  serializeJson(doc, body);
  return post(API_URL, body);
}

// Endpoint batch diturunkan dari API_URL (.../ingest/location -> .../ingest/locations)
// kecuali API_BATCH_URL diisi eksplisit di config.h.
String WifiTransport::batchUrl() {
#ifdef API_BATCH_URL
  return API_BATCH_URL;
#else
  String url = API_URL;
  if (url.endsWith("/location")) url += "s";
  return url;
#endif
}

bool WifiTransport::sendBatch(const LocationPoint* points, size_t count) {
  if (count == 0) return true;
  if (count == 1) return send(points[0]);

  JsonDocument doc;
  JsonArray arr = doc["locations"].to<JsonArray>();
  for (size_t i = 0; i < count; i++) {
    pointToJson(points[i], arr.add<JsonObject>());
  }
  String body;
  serializeJson(doc, body);
  return post(batchUrl(), body);
}
