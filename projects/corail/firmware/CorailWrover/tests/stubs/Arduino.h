#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

// Doubles de peripheriques pour tester les vrais chemins du sketch sur Mac.
// Aucun de ces fichiers ne pilote ou n'ouvre de materiel.
constexpr uint8_t INPUT = 0, OUTPUT = 1, INPUT_PULLUP = 2, LOW = 0, HIGH = 1;
constexpr int ADC_11db = 3, SERIAL_8N1 = 0;
inline uint32_t fakeNow = 0;
inline uint8_t fakeDigital[64] = {};
inline uint16_t fakeAnalog[64] = {};
inline unsigned long fakeEchoPulse = 0;
inline bool fakePwmAttached[64] = {};
inline uint32_t fakePwmDuty[64] = {}, fakeTone[64] = {};
inline unsigned fakeLedShows = 0;

inline uint32_t millis() { return fakeNow; }
inline void delay(uint32_t ms) { fakeNow += ms; }
inline void delayMicroseconds(uint32_t) {}
inline void pinMode(uint8_t, uint8_t) {}
inline void digitalWrite(uint8_t, uint8_t) {}
inline int digitalRead(uint8_t pin) { return fakeDigital[pin]; }
inline uint16_t analogRead(uint8_t pin) { return fakeAnalog[pin]; }
inline void analogReadResolution(int) {}
inline void analogSetAttenuation(int) {}
inline unsigned long pulseIn(uint8_t, uint8_t, unsigned long) { return fakeEchoPulse; }
inline void randomSeed(unsigned long) {}
inline long random(long low, long) { return low; }
template <typename T> T constrain(T value, T low, T high) {
  return value < low ? low : value > high ? high : value;
}
inline bool ledcAttachChannel(uint8_t pin, uint32_t, uint8_t, uint8_t) {
  fakePwmAttached[pin] = true; return true;
}
inline bool ledcDetach(uint8_t pin) { fakePwmAttached[pin] = false; fakePwmDuty[pin] = 0; return true; }
inline bool ledcWrite(uint8_t pin, uint32_t duty) { fakePwmDuty[pin] = duty; return fakePwmAttached[pin]; }
inline uint32_t ledcWriteTone(uint8_t pin, uint32_t hz) { fakeTone[pin] = hz; return hz; }

class Stream {
 public:
  int available() { return 0; }
  int read() { return -1; }
  template <typename... Args> void print(Args...) {}
  template <typename... Args> void println(Args...) {}
  void printf(const char *, ...) {}
};
class HardwareSerial : public Stream {
 public:
  explicit HardwareSerial(int) {}
  template <typename... Args> void begin(Args...) {}
  void end() {}
  void setRxBufferSize(size_t) {}
};
inline HardwareSerial Serial(0);
