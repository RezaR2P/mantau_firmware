# Mantau firmware

ESP32 + modul GPS (NEO) yang mengirim posisi ke backend Mantau.

## Persiapan

1. Salin `include/config.example.h` menjadi `include/config.h` dan isi WiFi, serial, dan kunci.
   `config.h` jangan di-commit.
2. Untuk server produksi (HTTPS), buat sertifikat root:
   ```bash
   scripts/make-root-ca.sh api.ezaa.me
   ```
   Skrip mengambil rantai dari server, mencari root di penyimpanan kepercayaan komputer Anda,
   memastikan rantainya valid, lalu menulis `include/root_ca.h`. Bandingkan sidik jari SHA-256
   yang dicetak dengan yang diumumkan penerbit. Berkas ini publik dan boleh di-commit.
3. Flash dengan PlatformIO (`pio run -t upload`).

## Perilaku

- Bergerak (kecepatan di atas `MOVING_SPEED_KMH` atau berpindah lebih dari `MIN_MOVE_METERS`):
  kirim tiap `SEND_INTERVAL_MS`.
- Diam: kirim tiap `IDLE_INTERVAL_MS` sebagai tanda hidup, dengan kecepatan 0.
- Berhenti atau mulai bergerak langsung dikirim.
- Jam sistem diambil dari GPS agar masa berlaku sertifikat TLS bisa diperiksa.

## Bila HTTPS gagal

Pesan `Gagal terhubung` pada monitor serial yang muncul terus berarti sertifikat tidak lagi
cocok (Cloudflare bisa berganti penerbit). Jalankan ulang `scripts/make-root-ca.sh`, lalu flash ulang.
