// Salin menjadi config.h, lalu isi
#pragma once
#define WIFI_SSID     "nama-hotspot"
#define WIFI_PASSWORD "password-hotspot"
#define API_URL       "http://IP-LAPTOP:3000/v1/ingest/location"
// DEVICE_SERIAL dan DEVICE_KEY: tempel dua baris dari keluaran provision.sh --auto
// (server) atau npm run provision-device -- --auto (lokal). Kunci hanya tampil sekali.
#define DEVICE_SERIAL "MNT-001"
#define DEVICE_KEY    "kunci-perangkat"
#define GPS_RX_PIN    16
#define GPS_TX_PIN    17
#define GPS_BAUD      9600
#define SEND_INTERVAL_MS 5000