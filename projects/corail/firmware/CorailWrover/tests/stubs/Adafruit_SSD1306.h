#pragma once
#include "Adafruit_GFX.h"
constexpr int SSD1306_SWITCHCAPVCC = 2;
class Adafruit_SSD1306 : public Adafruit_GFX {
 public:
  template <typename... Args> explicit Adafruit_SSD1306(Args...) {}
  bool begin(int, uint8_t, bool, bool) { return true; }
  void clearDisplay() {}
  void display() {}
};
