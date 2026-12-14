#pragma once
// Menyusun teks status untuk layar. Sengaja tidak bergantung pada Arduino
// supaya bisa diuji di komputer biasa (lihat test/status_text_test.cpp).
#include <stddef.h>
#include <stdint.h>

enum class WifiState : uint8_t { Connected, Searching, NoSsid, BadPassword };

struct StatusSnapshot {
  const char* serial;

  WifiState wifi;
  int wifiRssi;            // dBm, hanya dipakai saat Connected

  bool gpsHasData;         // modul GPS mengirim data NMEA
  bool gpsFix;             // posisi dan waktu masih baru
  uint8_t satellites;
  uint32_t gpsWaitSec;     // lama mencari sinyal sejak fix terakhir (atau sejak menyala)

  bool sending;            // sedang mengirim ke server
  int lastCode;            // 0 belum pernah mencoba, 201 sukses, >0 kode HTTP lain, <0 gagal koneksi
  bool everSent;           // pernah berhasil mengirim
  uint32_t secSinceOk;     // detik sejak kiriman sukses terakhir
  uint32_t sentCount;

  bool moving;
  int speedKmh;

  bool hasClock;           // jam lokal diketahui (dari GPS)
  uint8_t hour;
  uint8_t minute;
};

constexpr int STATUS_LINES = 6;
constexpr int STATUS_LINE_LEN = 22;  // 21 karakter + NUL, selebar layar 128 px dengan huruf 6 px

void buildStatusLines(const StatusSnapshot& s, char out[STATUS_LINES][STATUS_LINE_LEN]);
