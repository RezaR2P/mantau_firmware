#pragma once
#include "transport.h"

// Antrian titik lokasi di flash (LittleFS), satu titik per baris:
//   recorded_at,latitude,longitude,speed_kmh,heading
// speed/heading kosong berarti tidak ada. Titik yang gagal terkirim
// disimpan di sini dan dikirim ulang berurutan saat koneksi kembali,
// jadi riwayat rute tidak bolong saat keluar jangkauan WiFi.
class OfflineQueue {
 public:
  // Pasang LittleFS dan hitung isi antrian. false bila flash tidak bisa dipakai;
  // firmware tetap jalan tanpa antrian (perilaku lama).
  bool begin();
  bool available() const { return mounted; }
  size_t size() const { return count; }

  // Tambahkan titik ke ujung antrian. Bila penuh, titik tertua dibuang.
  bool push(const LocationPoint& point);
  // Baca sampai maxCount titik tertua tanpa menghapusnya.
  size_t peek(LocationPoint* out, size_t maxCount);
  // Hapus n titik tertua (setelah berhasil terkirim).
  void drop(size_t n);

 private:
  bool mounted = false;
  size_t count = 0;
  void trimToLimit();
};
