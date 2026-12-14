// Uji di komputer biasa:  g++ -Wall -Wextra -I src host_test/status_text_test.cpp src/status_text.cpp -o /tmp/st && /tmp/st
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "status_text.h"

static StatusSnapshot base() {
  StatusSnapshot s = {};
  s.serial = "MNT-003";
  s.wifi = WifiState::Searching;
  return s;
}

static void show(const char* title, const StatusSnapshot& s) {
  char l[STATUS_LINES][STATUS_LINE_LEN];
  buildStatusLines(s, l);
  printf("--- %s\n", title);
  for (int i = 0; i < STATUS_LINES; i++) {
    printf("|%-21s|\n", l[i]);
    assert(strlen(l[i]) <= 21);
  }
}

static const char* line(const StatusSnapshot& s, int i) {
  static char l[STATUS_LINES][STATUS_LINE_LEN];
  buildStatusLines(s, l);
  return l[i];
}

int main() {
  StatusSnapshot s = base();
  show("baru menyala", s);
  assert(strcmp(line(s, 0), "MNT-003") == 0);
  assert(strcmp(line(s, 1), "WiFi: Mencari...") == 0);
  assert(strcmp(line(s, 2), "GPS : Tak ada data") == 0);
  assert(strcmp(line(s, 3), "Kirim: Menunggu") == 0);
  assert(strcmp(line(s, 4), "Mode: -") == 0);

  s.gpsHasData = true; s.satellites = 3; s.gpsWaitSec = 45;
  s.wifi = WifiState::Connected; s.wifiRssi = -63;
  show("cari satelit", s);
  assert(strcmp(line(s, 1), "WiFi: OK -63dBm") == 0);
  assert(strcmp(line(s, 2), "GPS : Cari 3sat 45s") == 0);

  s.gpsWaitSec = 125; s.satellites = 12;
  assert(strcmp(line(s, 2), "GPS : Cari 12sat 2m") == 0);

  s.gpsFix = true; s.satellites = 8; s.hasClock = true; s.hour = 14; s.minute = 5;
  s.lastCode = 201; s.everSent = true; s.secSinceOk = 12; s.sentCount = 128;
  show("fix, diam, terkirim", s);
  assert(strcmp(line(s, 0), "MNT-003        14:05") == 0);
  assert(strcmp(line(s, 2), "GPS : Fix, 8 sat") == 0);
  assert(strcmp(line(s, 3), "Kirim: OK 12s lalu") == 0);
  assert(strcmp(line(s, 4), "Mode: Diam") == 0);
  assert(strcmp(line(s, 5), "Terkirim: 128") == 0);

  s.moving = true; s.speedKmh = 32; s.secSinceOk = 4000;
  show("bergerak", s);
  assert(strcmp(line(s, 4), "Mode: Bergerak 32km/j") == 0);
  assert(strcmp(line(s, 3), "Kirim: OK 66m lalu") == 0);

  s.lastCode = 401;
  assert(strcmp(line(s, 3), "Kirim: DITOLAK 401") == 0);
  s.lastCode = -1;
  assert(strcmp(line(s, 3), "Kirim: Gagal koneksi") == 0);
  s.sending = true;
  assert(strcmp(line(s, 3), "Kirim: Mengirim...") == 0);

  s.wifi = WifiState::NoSsid;
  show("hotspot tidak ada", s);
  assert(strcmp(line(s, 1), "WiFi: Hotspot tdk ada") == 0);
  s.wifi = WifiState::BadPassword;
  assert(strcmp(line(s, 1), "WiFi: Sandi salah") == 0);

  s.serial = "MNT-DENGAN-SERIAL-SANGAT-PANJANG-SEKALI";
  show("serial panjang", s);

  puts("SEMUA UJI LULUS");
  return 0;
}
