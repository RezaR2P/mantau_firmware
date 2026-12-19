// Salin menjadi config.h, lalu isi
#pragma once
#define WIFI_SSID     "nama-hotspot"
#define WIFI_PASSWORD "password-hotspot"

// Server produksi memakai HTTPS (Cloudflare memaksa HTTPS). Buat include/root_ca.h
// dengan scripts/make-root-ca.sh. Untuk uji lokal tanpa TLS pakai http://IP-LAPTOP:3000/...
#define API_URL       "https://api.ezaa.me/v1/ingest/location"

// DEVICE_SERIAL dan DEVICE_KEY: tempel dua baris dari keluaran provision.sh --auto
// (server) atau npm run provision-device -- --auto (lokal). Kunci hanya tampil sekali.
#define DEVICE_SERIAL "MNT-001"
#define DEVICE_KEY    "kunci-perangkat"

#define GPS_RX_PIN    16
#define GPS_TX_PIN    17
#define GPS_BAUD      9600

// Opsional (nilai di bawah adalah bawaan bila baris ini dihapus)
#define SEND_INTERVAL_MS  5000    // jeda kirim saat kendaraan bergerak
#define IDLE_INTERVAL_MS  60000   // jeda kirim saat diam (server menganggap offline setelah 10 menit)
#define MOVING_SPEED_KMH  3       // di atas ini dianggap bergerak
#define MIN_MOVE_METERS   30      // berpindah sejauh ini dianggap bergerak walau pelan
#define QUEUE_MAX_POINTS  500     // maks titik di antrian offline (LittleFS), tertua dibuang bila penuh
#define QUEUE_FLUSH_BATCH 20      // titik antrian yang dikirim per siklus saat koneksi kembali
// #define API_BATCH_URL "https://api.ezaa.me/v1/ingest/locations"  // bawaan: API_URL + "s"
