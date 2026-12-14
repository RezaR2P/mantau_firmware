#include "display.h"

#if OLED_ENABLED

#include <U8g2lib.h>
#include <Wire.h>

// Kebanyakan modul 0,96" memakai SSD1306. Modul 1,3" atau yang bergambar
// bergeser dan berderau di tepi biasanya SH1106: tambahkan #define OLED_SH1106 di config.h.
#ifdef OLED_SH1106
static U8G2_SH1106_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);
#else
static U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);
#endif

void displayBegin() {
  oled.begin();
  oled.setBusClock(400000);
  oled.setFont(u8g2_font_6x10_tf);
  oled.setContrast(160);
}

void displaySplash(const char* title, const char* subtitle) {
  oled.clearBuffer();
  oled.setFont(u8g2_font_helvB14_tr);
  oled.drawStr((128 - oled.getStrWidth(title)) / 2, 30, title);
  oled.setFont(u8g2_font_6x10_tf);
  oled.drawStr((128 - oled.getStrWidth(subtitle)) / 2, 50, subtitle);
  oled.sendBuffer();
}

void displayShow(const StatusSnapshot& status, bool blink) {
  char lines[STATUS_LINES][STATUS_LINE_LEN];
  buildStatusLines(status, lines);

  oled.clearBuffer();
  oled.setFont(u8g2_font_6x10_tf);

  // Judul: batang putih dengan huruf gelap
  oled.setDrawColor(1);
  oled.drawBox(0, 0, 128, 11);
  oled.setDrawColor(0);
  oled.drawStr(1, 9, lines[0]);
  oled.setDrawColor(1);

  for (int i = 1; i < STATUS_LINES; i++) {
    oled.drawStr(0, 11 + 10 * i, lines[i]);
  }

  // Titik berkedip di pojok kanan bawah: tanda program masih berjalan
  if (blink) oled.drawBox(122, 58, 5, 5);

  oled.sendBuffer();
}

#else  // tanpa layar: semua fungsi kosong

void displayBegin() {}
void displaySplash(const char*, const char*) {}
void displayShow(const StatusSnapshot&, bool) {}

#endif
