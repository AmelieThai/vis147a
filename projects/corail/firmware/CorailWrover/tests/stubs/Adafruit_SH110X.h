#pragma once
#include "Adafruit_GFX.h"
class Adafruit_SH1106G : public Adafruit_GFX {
 public:
  template <typename... Args> explicit Adafruit_SH1106G(Args...) {}
  bool begin(uint8_t, bool) { return true; }
  void clearDisplay() {}
  void display() {}
};
