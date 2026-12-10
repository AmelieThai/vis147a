#pragma once
#include "Arduino.h"
#include <assert.h>
constexpr int NEO_GRB = 0, NEO_KHZ800 = 0;
class Adafruit_NeoPixel {
 public:
  Adafruit_NeoPixel(uint16_t count, uint8_t, int) : count_(count) { assert(count <= 300); }
  uint16_t numPixels() const { return count_; }
  void begin() {}
  void setBrightness(uint8_t) {}
  void clear() { for (auto &pixel : pixels_) pixel = 0; }
  void show() { ++fakeLedShows; }
  void setPixelColor(uint16_t index, uint8_t r, uint8_t g, uint8_t b) {
    assert(index < count_);
    pixels_[index] = uint32_t(r) << 16 | uint32_t(g) << 8 | b;
  }
  uint32_t getPixelColor(uint16_t index) const { assert(index < count_); return pixels_[index]; }
  uint32_t ColorHSV(uint16_t, uint8_t, uint8_t level) { return uint32_t(level) << 16; }
 private:
  uint16_t count_;
  uint32_t pixels_[300] = {};
};
