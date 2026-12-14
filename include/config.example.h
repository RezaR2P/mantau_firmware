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

// Layar OLED 128x64 I2C (SDA = GPIO21, SCL = GPIO22). Bawaan: aktif, driver SSD1306.
// #define OLED_ENABLED 0     // aktifkan baris ini bila perangkat tanpa layar
// #define OLED_SH1106        // aktifkan bila gambar bergeser atau berderau di tepi
// #define LOCAL_UTC_OFFSET_H 7   // zona waktu jam di layar (7 = WIB)
