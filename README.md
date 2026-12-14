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
3. Rakit layar OLED (lihat bagian di bawah), lalu flash dengan PlatformIO (`pio run -t upload`).

## Perilaku

- Bergerak (kecepatan di atas `MOVING_SPEED_KMH` atau berpindah lebih dari `MIN_MOVE_METERS`):
  kirim tiap `SEND_INTERVAL_MS`.
- Diam: kirim tiap `IDLE_INTERVAL_MS` sebagai tanda hidup, dengan kecepatan 0.
- Berhenti atau mulai bergerak langsung dikirim.
- Jam sistem diambil dari GPS agar masa berlaku sertifikat TLS bisa diperiksa.

## Bila HTTPS gagal

Pesan `Gagal terhubung` pada monitor serial yang muncul terus berarti sertifikat tidak lagi
cocok (Cloudflare bisa berganti penerbit). Jalankan ulang `scripts/make-root-ca.sh`, lalu flash ulang.

## Layar OLED

Modul OLED 0,96" 128x64 dengan 4 pin (I2C) menampilkan status perangkat, jadi Anda bisa
melihat keadaannya walau hanya dicolok ke power bank.

Sambungan (ESP32 DevKit):

| Pin layar | ESP32 |
|-----------|-------|
| GND | GND |
| VCC | 3V3 |
| SCL | GPIO22 |
| SDA | GPIO21 |

Urutan pin berbeda antarmerek. Baca tulisan kecil di sisi depan papan (di dekat pin), jangan
menebak dari foto atau dari modul lain. VCC dan GND yang tertukar bisa merusak layar.
Pin GPS (16 dan 17) tidak berubah.

Isi layar:

```
MNT-003        14:05    serial dan jam (WIB, dari GPS)
WiFi: OK -63dBm         Mencari... / Hotspot tdk ada / Sandi salah
GPS : Fix, 8 sat        Cari 3sat 45s / Tak ada data
Kirim: OK 12s lalu      Menunggu / Mengirim... / DITOLAK 401 / Gagal koneksi
Mode: Bergerak 32km/j   atau Diam
Terkirim: 128           jumlah kiriman sukses, titik berkedip = program hidup
```

- `DITOLAK 401`: serial atau kunci perangkat salah.
- `Gagal koneksi`: server tidak terjangkau atau TLS gagal (lihat bagian HTTPS di atas).
- Layar kosong: periksa kabel, lalu coba alamat lain. Modul dengan resistor di punggung
  biasanya beralamat 0x3C, yang dipakai kode ini.
- Gambar bergeser atau berderau di tepi: tambahkan `#define OLED_SH1106` di `config.h`.
- Tanpa layar: `#define OLED_ENABLED 0`.
