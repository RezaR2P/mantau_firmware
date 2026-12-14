#!/usr/bin/env bash
# Membuat include/root_ca.h berisi sertifikat root yang memvalidasi server API.
#
# Cara kerja: mengambil rantai sertifikat dari server, mencari sertifikat root
# di penyimpanan kepercayaan komputer Anda (bukan dari internet), memastikan
# rantainya benar-benar tervalidasi, lalu menulisnya sebagai teks C++.
# Hasilnya data publik, aman di-commit.
#
# Pemakaian: scripts/make-root-ca.sh [host] [port]
#   CA_BUNDLE=/jalur/bundle.pem  mengganti lokasi penyimpanan root bawaan
set -euo pipefail

HOST="${1:-api.ezaa.me}"
PORT="${2:-443}"
BUNDLE="${CA_BUNDLE:-/etc/ssl/certs/ca-certificates.crt}"
OUT="$(cd "$(dirname "$0")/.." && pwd)/include/root_ca.h"

command -v openssl >/dev/null || { echo "openssl belum terpasang" >&2; exit 1; }
[ -r "$BUNDLE" ] || { echo "Penyimpanan root tidak ditemukan: $BUNDLE (atur CA_BUNDLE)" >&2; exit 1; }

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

echo "Mengambil rantai sertifikat dari $HOST:$PORT ..."
openssl s_client -connect "$HOST:$PORT" -servername "$HOST" -showcerts </dev/null 2>/dev/null |
  awk -v d="$work" '
    /-----BEGIN CERTIFICATE-----/ { n++; p = 1 }
    p { print > (d "/served" n ".pem") }
    /-----END CERTIFICATE-----/ { p = 0 }'

count=$(find "$work" -name 'served*.pem' | wc -l)
[ "$count" -ge 1 ] || { echo "Server tidak mengirim sertifikat. Periksa host dan jaringan." >&2; exit 1; }
echo "Server mengirim $count sertifikat."

# Sertifikat paling atas yang dikirim server; penerbitnya adalah root yang dicari
top="$work/served$count.pem"
top_subject=$(openssl x509 -in "$top" -noout -subject -nameopt RFC2253)
top_issuer=$(openssl x509 -in "$top" -noout -issuer -nameopt RFC2253)

# Pecah penyimpanan root menjadi satu berkas per sertifikat
awk -v d="$work" '
  /-----BEGIN CERTIFICATE-----/ { n++; p = 1 }
  p { print > (d "/store" n ".pem") }
  /-----END CERTIFICATE-----/ { p = 0 }' "$BUNDLE"

# Dua nama yang mungkin menjadi jangkar: sertifikat teratas itu sendiri (root yang
# di komputer ini berdiri sendiri, meski server mengirim versi tanda-silangnya),
# atau penerbitnya. Cloudflare memakai root yang ditandatangani silang, jadi
# yang pertama biasanya yang dipakai.
subject_dn="${top_subject#subject=}"
issuer_dn="${top_issuer#issuer=}"

root=""
for wanted in "$subject_dn" "$issuer_dn"; do
  for cert in "$work"/store*.pem; do
    subject=$(openssl x509 -in "$cert" -noout -subject -nameopt RFC2253)
    [ "${subject#subject=}" = "$wanted" ] || continue
    # Pastikan rantai benar-benar tervalidasi dengan jangkar ini, bukan hanya namanya cocok
    if openssl verify -CAfile "$cert" -untrusted <(cat "$work"/served*.pem) "$work/served1.pem" >/dev/null 2>&1; then
      root="$cert"
      break 2
    fi
  done
done

[ -n "$root" ] || {
  echo "Tidak ada root di $BUNDLE yang memvalidasi rantai server." >&2
  echo "Nama yang dicari: $subject_dn  atau  $issuer_dn" >&2
  exit 1
}

echo
echo "Root yang dipakai:"
openssl x509 -in "$root" -noout -subject -issuer -dates -fingerprint -sha256 | sed 's/^/  /'
echo

{
  echo "#pragma once"
  echo "// Dibuat oleh scripts/make-root-ca.sh untuk $HOST. Jangan diedit manual."
  echo "// Bila koneksi HTTPS mulai gagal (Cloudflare bisa berganti penerbit), jalankan ulang skrip."
  echo 'static const char ROOT_CA[] = R"CERT('
  openssl x509 -in "$root"
  echo ')CERT";'
} > "$OUT"

echo "Ditulis: $OUT"
echo "Bandingkan sidik jari SHA-256 di atas dengan yang diumumkan penerbit sebelum mem-flash."
