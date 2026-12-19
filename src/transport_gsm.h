#pragma once
#include "transport.h"

// Stub transport GSM/SIM800L V2 untuk nanti, saat modulnya ada.
// Rencana implementasi:
//   - UART1 di GPIO26 (TX) / GPIO27 (RX), baud 9600, perintah AT.
//   - Registrasi jaringan + GPRS dengan APN operator, lalu HTTP POST
//     (AT+HTTPINIT dst.) ke endpoint yang sama, header perangkat yang sama.
//   - Daya dari rel 5V/2A terpisah, JANGAN dari pin 3V3 ESP32
//     (lihat docs/skema-daya.md).
//   - TLS di SIM800 sangat terbatas; kemungkinan HTTP polos, jadi kunci
//     perangkat harus bisa dicabut/diganti dari server.
// Selama stub ini dipakai, ready() selalu false sehingga titik lokasi
// masuk antrian offline dan tidak hilang.
class GsmTransport : public Transport {
 public:
  void begin() override {}
  bool ready() override { return false; }
  bool send(const LocationPoint& point) override {
    (void)point;
    return false;
  }
};
