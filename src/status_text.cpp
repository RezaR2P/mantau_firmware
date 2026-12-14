#include "status_text.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

// Menulis teks terformat lalu memotongnya ke lebar layar (21 karakter).
// Pemotongan dilakukan di sini, bukan oleh snprintf, agar hasilnya terkendali.
static void put(char* dst, const char* fmt, ...) {
  char tmp[64];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(tmp, sizeof(tmp), fmt, ap);
  va_end(ap);
  strncpy(dst, tmp, STATUS_LINE_LEN - 1);
  dst[STATUS_LINE_LEN - 1] = '\0';
}

// Lama waktu dipendekkan agar muat: 45s, 12m, 3j
static void formatDuration(uint32_t sec, char* buf, size_t n) {
  if (sec < 100) snprintf(buf, n, "%us", (unsigned)sec);
  else if (sec < 6000) snprintf(buf, n, "%um", (unsigned)(sec / 60));
  else snprintf(buf, n, "%uj", (unsigned)(sec / 3600));
}

void buildStatusLines(const StatusSnapshot& s, char out[STATUS_LINES][STATUS_LINE_LEN]) {
  char dur[8];

  // Baris 0: judul (serial perangkat dan jam)
  if (s.hasClock) {
    put(out[0], "%-15.15s%02u:%02u", s.serial, (unsigned)s.hour, (unsigned)s.minute);
  } else {
    put(out[0], "%.21s", s.serial);
  }

  // Baris 1: WiFi
  switch (s.wifi) {
    case WifiState::Connected:
      put(out[1], "WiFi: OK %ddBm", s.wifiRssi);
      break;
    case WifiState::NoSsid:
      put(out[1], "WiFi: Hotspot tdk ada");
      break;
    case WifiState::BadPassword:
      put(out[1], "WiFi: Sandi salah");
      break;
    default:
      put(out[1], "WiFi: Mencari...");
      break;
  }

  // Baris 2: GPS
  if (!s.gpsHasData) {
    put(out[2], "GPS : Tak ada data");
  } else if (s.gpsFix) {
    put(out[2], "GPS : Fix, %u sat", (unsigned)s.satellites);
  } else {
    formatDuration(s.gpsWaitSec, dur, sizeof(dur));
    put(out[2], "GPS : Cari %usat %s", (unsigned)s.satellites, dur);
  }

  // Baris 3: pengiriman ke server
  if (s.sending) {
    put(out[3], "Kirim: Mengirim...");
  } else if (s.lastCode == 0) {
    put(out[3], "Kirim: Menunggu");
  } else if (s.lastCode == 201) {
    formatDuration(s.secSinceOk, dur, sizeof(dur));
    put(out[3], "Kirim: OK %s lalu", dur);
  } else if (s.lastCode > 0) {
    put(out[3], "Kirim: DITOLAK %d", s.lastCode);
  } else {
    put(out[3], "Kirim: Gagal koneksi");
  }

  // Baris 4: bergerak atau diam (hanya bermakna bila posisi ada)
  if (!s.gpsFix) {
    put(out[4], "Mode: -");
  } else if (s.moving) {
    put(out[4], "Mode: Bergerak %dkm/j", s.speedKmh);
  } else {
    put(out[4], "Mode: Diam");
  }

  // Baris 5: jumlah kiriman sukses
  put(out[5], "Terkirim: %u", (unsigned)s.sentCount);
}
