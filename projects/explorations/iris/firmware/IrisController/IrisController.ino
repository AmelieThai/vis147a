#include <Adafruit_NeoPixel.h>
#include <U8x8lib.h>
#include <Wire.h>
#include "Behavior.h"

// Reference build: 5 V UNO R3, 3 positional servos, HC-SR04,
// 3 x 3 RGB GRB/800 kHz pixels in one serial chain, SSD1306 128x64 I2C.
constexpr uint8_t SERVO[iris::PANELS] = {3, 5, 9};
constexpr uint8_t STRIP_PIN = 6, TRIG_PIN = 7, ECHO_PIN = 8, OLED_ADDRESS = 0x3c;
constexpr uint32_t FRAME_US = 20000UL;
constexpr int CENTER_US[iris::PANELS] = {1500, 1500, 1500};
constexpr int8_t DIRECTION[iris::PANELS] = {1, 1, 1};
constexpr int US_PER_DEGREE[iris::PANELS] = {10, 10, 10};
constexpr bool CENTER_ONLY = false;  // Set true for fitting the servo horns.
Adafruit_NeoPixel strip(9, STRIP_PIN, NEO_GRB + NEO_KHZ800);
U8X8_SSD1306_128X64_NONAME_HW_I2C oled(U8X8_PIN_NONE);
iris::Controller model;
uint32_t lastFrame;
uint16_t lastRange = 0;
uint8_t frameInCycle = 0;
bool hasDisplay = false;
char shownState[7] = {}, shownRange[3] = {};

uint16_t readRangeMm() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  const unsigned long us = pulseIn(ECHO_PIN, HIGH, 7000UL);
  const uint16_t mm = (us * 10UL + 29) / 58;
  return (mm >= 20 && mm <= 1000) ? mm : 0;
}

void updatePanelHardware() {
  // Sequential 1–2 ms pulses share a 20 ms frame. Send pixels after all
  // pulses end, so NeoPixel's interrupt masking cannot stretch a servo pulse.
  for (uint8_t i = 0; i < iris::PANELS; ++i) {
    const int offset = CENTER_ONLY ? 0 : model.yaw10[i] * US_PER_DEGREE[i] / 10;
    const int pulse = constrain(CENTER_US[i] + DIRECTION[i] * offset, 1000, 2000);
    const uint32_t start = micros();
    digitalWrite(SERVO[i], HIGH);
    while (uint32_t(micros() - start) < uint16_t(pulse)) { /* pulse in progress */ }
    digitalWrite(SERVO[i], LOW);
  }
  strip.fill(strip.Color(model.amber, model.amber * 7 / 16, model.amber / 20));
  strip.show();
}

void updateDisplay() {
  if (!hasDisplay) return;
  // One changed glyph per frame keeps the I2C work out of the timing budget
  // for echo capture. The display is a sidecar: remove it and motion still runs.
  const char* text = iris::modeName(model.mode);
  const uint8_t length = strlen(text);
  for (uint8_t i = 0; i < 7; ++i) {
    const char c = i < length ? text[i] : ' ';
    if (c != shownState[i]) {
      oled.draw2x2Glyph(2 * i, 2, c);
      shownState[i] = c;
      return;
    }
  }
  char range[5] = " --";
  if (lastRange) snprintf(range, sizeof(range), "%3u", (lastRange + 5U) / 10U);
  for (uint8_t i = 0; i < 3; ++i) {
    if (range[i] != shownRange[i]) {
      oled.drawGlyph(i, 6, range[i]);
      shownRange[i] = range[i];
      return;
    }
  }
}

void logSample() {
  Serial.print(millis()); Serial.print(','); Serial.print(lastRange); Serial.print(',');
  Serial.print(iris::modeName(model.mode));
  for (uint8_t i = 0; i < iris::PANELS; ++i) {
    Serial.print(','); Serial.print(CENTER_ONLY ? 0 : model.yaw10[i]);
  }
  Serial.print(','); Serial.println(model.amber);
}

void setup() {
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  for (uint8_t i = 0; i < iris::PANELS; ++i) pinMode(SERVO[i], OUTPUT);
  strip.begin(); strip.clear(); strip.show();
  Wire.begin();
  Wire.setWireTimeout(1500, true);
  Wire.beginTransmission(OLED_ADDRESS);
  hasDisplay = Wire.endTransmission() == 0;
  if (hasDisplay) {
    oled.setI2CAddress(OLED_ADDRESS << 1);  // U8x8 expects the shifted address.
    oled.setBusClock(400000);
    oled.begin();
    Wire.setWireTimeout(1500, true);
    oled.setFont(u8x8_font_chroma48medium8_r);
    oled.clearDisplay();
    oled.drawString(0, 0, "IRIS");
    oled.drawString(4, 6, "cm");
  }
  Serial.begin(115200);
  Serial.println(F("ms,range_mm,state,left_yaw10,center_yaw10,right_yaw10,amber_red"));
  lastFrame = micros() - FRAME_US;
}

void loop() {
  const uint32_t now = micros();
  if (uint32_t(now - lastFrame) < FRAME_US) return;
  lastFrame = now;
  model.frame();
  updatePanelHardware();
  if (++frameInCycle == 4) {
    frameInCycle = 0;
    lastRange = readRangeMm();
    model.sample(lastRange);
    logSample();
  } else {
    updateDisplay();
  }
}
