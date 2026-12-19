#pragma once
#include <Arduino.h>

// Satu titik lokasi yang siap dikirim, bebas dari cara pengirimannya.
// recordedAt format ISO 8601 UTC, contoh "2026-12-19T10:00:00Z".
struct LocationPoint {
  double latitude = 0;
  double longitude = 0;
  float speedKmh = 0;
  bool hasSpeed = false;
  float heading = 0;
  bool hasHeading = false;
  char recordedAt[25] = "";
};

// Antarmuka pengiriman lokasi. Implementasi sekarang WiFi (transport_wifi),
// nanti GSM/SIM800 (transport_gsm) tinggal mengisi antarmuka yang sama
// tanpa mengubah logika utama dan antrian offline.
class Transport {
 public:
  virtual ~Transport() = default;

  // Siapkan transport (mis. mulai koneksi). Dipanggil sekali dari setup().
  virtual void begin() = 0;
  // true bila transport siap mengirim sekarang (mis. WiFi terhubung).
  virtual bool ready() = 0;
  // Kirim satu titik. true hanya bila server menerima (HTTP 201).
  virtual bool send(const LocationPoint& point) = 0;
  // Kirim banyak titik sekaligus (buffer offline). Implementasi bawaan
  // mengirim satu-satu; transport yang mendukung batch menimpanya.
  virtual bool sendBatch(const LocationPoint* points, size_t count) {
    for (size_t i = 0; i < count; i++) {
      if (!send(points[i])) return false;
    }
    return true;
  }
};
