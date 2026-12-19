#include "offline_queue.h"

#include <LittleFS.h>

#include "config.h"

#ifndef QUEUE_MAX_POINTS
#define QUEUE_MAX_POINTS 500
#endif

static const char* QUEUE_PATH = "/queue.txt";
static const char* TMP_PATH = "/queue.tmp";

bool OfflineQueue::begin() {
  // formatOnFail: partisi kosong diformat sekali, bukan gagal selamanya
  mounted = LittleFS.begin(true);
  if (!mounted) {
    Serial.println("LittleFS gagal dipasang, antrian offline nonaktif");
    return false;
  }
  count = 0;
  File f = LittleFS.open(QUEUE_PATH, "r");
  if (f) {
    while (f.available()) {
      if (f.read() == '\n') count++;
    }
    f.close();
  }
  if (count > 0) Serial.printf("Antrian offline: %u titik menunggu terkirim\n", (unsigned)count);
  return true;
}

static String pointToLine(const LocationPoint& p) {
  char buf[96];
  // 7 desimal ~1 cm, sama dengan ketelitian kolom DECIMAL(10,7) di server
  int n = snprintf(buf, sizeof(buf), "%s,%.7f,%.7f,", p.recordedAt, p.latitude, p.longitude);
  String line(buf, n);
  if (p.hasSpeed) line += String(p.speedKmh, 2);
  line += ',';
  if (p.hasHeading) line += String(p.heading, 2);
  line += '\n';
  return line;
}

static bool lineToPoint(const String& line, LocationPoint& p) {
  // recorded_at,latitude,longitude,speed_kmh,heading
  int c1 = line.indexOf(',');
  int c2 = line.indexOf(',', c1 + 1);
  int c3 = line.indexOf(',', c2 + 1);
  int c4 = line.indexOf(',', c3 + 1);
  if (c1 < 0 || c2 < 0 || c3 < 0 || c4 < 0) return false;

  String ts = line.substring(0, c1);
  if (ts.length() >= sizeof(p.recordedAt)) return false;
  ts.toCharArray(p.recordedAt, sizeof(p.recordedAt));
  p.latitude = line.substring(c1 + 1, c2).toDouble();
  p.longitude = line.substring(c2 + 1, c3).toDouble();

  String speed = line.substring(c3 + 1, c4);
  p.hasSpeed = speed.length() > 0;
  p.speedKmh = p.hasSpeed ? speed.toFloat() : 0;

  String heading = line.substring(c4 + 1);
  heading.trim();
  p.hasHeading = heading.length() > 0;
  p.heading = p.hasHeading ? heading.toFloat() : 0;
  return true;
}

bool OfflineQueue::push(const LocationPoint& point) {
  if (!mounted) return false;
  File f = LittleFS.open(QUEUE_PATH, "a");
  if (!f) return false;
  bool ok = f.print(pointToLine(point)) > 0;
  f.close();
  if (ok) {
    count++;
    if (count > QUEUE_MAX_POINTS) trimToLimit();
  }
  return ok;
}

size_t OfflineQueue::peek(LocationPoint* out, size_t maxCount) {
  if (!mounted || count == 0 || maxCount == 0) return 0;
  File f = LittleFS.open(QUEUE_PATH, "r");
  if (!f) return 0;
  size_t n = 0;
  while (n < maxCount && f.available()) {
    String line = f.readStringUntil('\n');
    if (line.length() == 0) continue;
    if (lineToPoint(line, out[n])) n++;
  }
  f.close();
  return n;
}

// Salin antrian ke file sementara sambil melewati skip baris pertama,
// lalu ganti file aslinya. Dipakai drop() dan trimToLimit().
static bool rewriteSkipping(size_t skip) {
  File in = LittleFS.open(QUEUE_PATH, "r");
  if (!in) return false;
  File out = LittleFS.open(TMP_PATH, "w");
  if (!out) {
    in.close();
    return false;
  }
  size_t skipped = 0;
  while (in.available()) {
    String line = in.readStringUntil('\n');
    if (line.length() == 0) continue;
    if (skipped < skip) {
      skipped++;
      continue;
    }
    out.println(line);
  }
  in.close();
  out.close();
  LittleFS.remove(QUEUE_PATH);
  return LittleFS.rename(TMP_PATH, QUEUE_PATH);
}

void OfflineQueue::drop(size_t n) {
  if (!mounted || n == 0) return;
  if (n >= count) {
    LittleFS.remove(QUEUE_PATH);
    count = 0;
    return;
  }
  if (rewriteSkipping(n)) count -= n;
}

void OfflineQueue::trimToLimit() {
  // Flash/antrian penuh: buang yang tertua, pertahankan rute terbaru
  size_t excess = count - QUEUE_MAX_POINTS;
  Serial.printf("Antrian penuh, membuang %u titik tertua\n", (unsigned)excess);
  drop(excess);
}
