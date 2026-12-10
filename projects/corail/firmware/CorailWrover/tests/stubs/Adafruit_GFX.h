#pragma once
#include "Arduino.h"
class Adafruit_GFX {
 public:
  void setFont(const void *) {}
  void setTextWrap(bool) {}
  void setTextColor(uint16_t) {}
  void setTextSize(uint8_t) {}
  void setCursor(int16_t, int16_t) {}
  template <typename... Args> void print(Args...) {}
};
