#pragma once
#include <Arduino.h>

// Layar status OLED I2C SSD1306 0,96" (128x64) di prototype:
// SDA GPIO21, SCL GPIO22, alamat 0x3C. Opsional — bila modul tidak
// terdeteksi saat begin(), firmware tetap jalan seperti biasa dan
// update() tidak melakukan apa-apa. Matikan dengan ENABLE_OLED 0
// di config.h bila layar tidak dipasang.
struct OledStatus {
  const char* serial = "";       // DEVICE_SERIAL, mis. "MNT-001"
  bool wifiConnected = false;
  const char* wifiSsid = "";     // SSID tujuan (config)
  char wifiIp[16] = "";          // IP saat tersambung, kosong bila belum
  bool gpsFix = false;
  unsigned satellites = 0;
  bool hasSpeed = false;
  float speedKmh = 0;
  const char* lastSend = "-";    // "OK", "Antri", "Gagal", "-"
  char lastSendTime[9] = "";     // "HH:MM:SS" UTC dari GPS, boleh kosong
  size_t queueSize = 0;          // titik menunggu di antrian offline
};

class OledDisplay {
 public:
  // Pasang I2C dan deteksi modul. false bila tidak ada/tidak terdeteksi;
  // dicatat di Serial, bukan kegagalan fatal.
  bool begin();
  bool available() const { return present; }
  // Gambar ulang status, dibatasi throttle dan hanya bila isi berubah,
  // supaya loop GPS/kirim tidak tertahan transfer I2C.
  void update(const OledStatus& status);

 private:
  bool present = false;
  unsigned long lastDraw = 0;
  char lastFrame[256] = "";
};
