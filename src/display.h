#pragma once
#include "config.h"
#include "status_text.h"

// Layar OLED 0,96" 128x64 (I2C: SDA GPIO21, SCL GPIO22). Beri komentar pada
// OLED_ENABLED di config.h (atau isi 0) bila perangkat dirakit tanpa layar.
#ifndef OLED_ENABLED
#define OLED_ENABLED 1
#endif

void displayBegin();
void displaySplash(const char* title, const char* subtitle);
void displayShow(const StatusSnapshot& status, bool blink);
