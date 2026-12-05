#pragma once
#include "Arduino.h"
class LiquidCrystal_I2C : public Print {
 public:
  char rows[2][17]; int col = 0, row = 0; bool overflow = false;
  LiquidCrystal_I2C(uint8_t, uint8_t, uint8_t) { memset(rows, ' ', sizeof(rows)); rows[0][16] = rows[1][16] = 0; }
  void init() {} void backlight() {}
  void setCursor(uint8_t c, uint8_t r) { col = c; row = r; }
  void write(char ch) override { sim::now_ms += 1; if (col >= 16) { overflow = true; return; } rows[row][col++] = ch; }
};
