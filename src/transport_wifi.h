#pragma once
#include "transport.h"

// Transport WiFi + HTTPS, perilaku sama seperti sebelum dipisah:
// header X-Device-Serial/X-Device-Key, verifikasi sertifikat root_ca.h.
class WifiTransport : public Transport {
 public:
  void begin() override;
  bool ready() override;
  bool send(const LocationPoint& point) override;
  bool sendBatch(const LocationPoint* points, size_t count) override;

 private:
  bool post(const String& url, const String& body);
  String batchUrl();
};
