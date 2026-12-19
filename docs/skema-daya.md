# Skema Daya Mantau (rancangan di kertas)

Rancangan suplai daya untuk carrier board Mantau: ESP32 DevKit V1 30 pin,
GPS GY-NEO6MV2, OLED I2C, dan slot SIM800L V2 (belum dipasang).
Belum ada yang dibeli; dokumen ini bahan gambar skematik KiCad nanti.

## Kebutuhan arus tiap blok

| Blok | Tegangan | Arus khas | Arus puncak |
|---|---|---|---|
| ESP32 (WiFi aktif) | 3,3 V | 80–160 mA | ~500 mA saat transmit WiFi |
| GPS NEO-6M | 3,3 V | 30–45 mA | ~50 mA |
| OLED 0,96" I2C | 3,3 V | 10–20 mA | ~25 mA |
| SIM800L | 3,7–4,2 V (chip) / 5 V (board V2) | 100–300 mA | **~2 A** saat transmit GSM |

Jebakan nomor satu project SIM800 adalah daya: arus puncak 2 A tidak boleh
diambil dari pin 3V3 ESP32 (regulator DevKit hanya ~500–800 mA), hasilnya
brownout dan ESP32 reset berulang.

## Arsitektur rel daya

```
Sumber (pilih satu)
  A. Aki kendaraan 12 V ── fuse ── buck 5 V/3 A ──┬─ rel 5 V
  B. Baterai Li-ion 1S + charger ─ boost/buck ────┘
  C. USB 5 V (meja uji saja, bukan untuk SIM800)

Rel 5 V (dari buck, minimal 3 A)
  ├─ SIM800L V2 (input 5 V board) + kapasitor 1000–2200 µF dekat modul
  ├─ VIN ESP32 DevKit (regulator onboard membuat 3,3 V untuk ESP32)
  └─ regulator 3,3 V terpisah (mis. AMS1117-3.3 / AP2112, ≥600 mA)
       ├─ GPS NEO-6M VCC
       └─ OLED VCC
```

Catatan:

- **Rel 3V3 terpisah untuk GPS/OLED.** Sekarang keduanya makan dari pin 3V3
  DevKit; aman untuk prototype, tapi di PCB lebih baik dari regulator sendiri
  supaya derau dan beban tidak mengganggu ESP32, dan regulator DevKit tidak
  kepanasan. Tambahkan kapasitor 10 µF + 100 nF di tiap modul.
- **Kapasitor besar di SIM800 wajib**: 1000–2200 µF low-ESR sedekat mungkin
  dengan pin daya modul, plus 100 nF keramik. Ini menahan tegangan saat
  lonjakan arus transmit 2 A yang sangat singkat.
- **Buck converter 5 V/3 A** dari aki 12 V (mis. modul LM2596/XL4015 yang
  disetel 5,0 V, atau buck tetap 5 V). Setel dan ukur tegangan keluaran
  dengan multimeter SEBELUM disambung ke rangkaian.
- Bila pakai baterai Li-ion: perlu modul charger + proteksi (mis. TP4056
  dengan proteksi) dan perhatikan arus puncak SIM800 terhadap kemampuan
  baterai (pilih sel yang sanggup discharge ≥2 A). Aki kendaraan lebih
  sederhana untuk tracker terpasang tetap.

## Proteksi

- **Fuse** di jalur masuk dari aki (mis. 2–3 A) sedekat mungkin dengan sumber.
- **Proteksi polaritas terbalik**: dioda seri (rugi ~0,3–0,7 V) atau MOSFET
  P-channel (rugi kecil) di input.
- **TVS dioda** (mis. SMBJ16A untuk jalur 12 V) menahan lonjakan tegangan
  kelistrikan kendaraan (load dump bisa puluhan volt sesaat).
- **Ground bersama**: semua GND (buck, ESP32, GPS, OLED, SIM800) satu titik
  ground plane di PCB; jalur daya SIM800 dibuat lebar (≥1 mm, lebih baik
  polygon) dan pendek.
- Antena GPS dan GSM jangan di atas ground plane dan jauhkan dari buck
  converter (sumber derau switching) supaya fix GPS tidak terganggu.

## Urutan uji saat hardware datang

1. Ukur keluaran buck = 5,0 V tanpa beban, lalu dengan beban dummy.
2. Pasang kapasitor besar, sambung SIM800 saja, uji registrasi jaringan
   sambil memantau tegangan rel 5 V (tidak boleh turun di bawah ~4,6 V).
3. Baru sambung ESP32/GPS/OLED, uji kirim lokasi lewat GSM.
4. Uji di kendaraan: starter mesin (tegangan aki turun sesaat) tidak boleh
   membuat ESP32 reset; bila reset, tambah kapasitor di rel 5 V.
