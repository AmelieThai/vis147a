#pragma once
#include <stdint.h>

namespace iris {
enum Mode : uint8_t { IDLE, FITTING, PRIVATE };
constexpr uint8_t PANELS = 3;
constexpr int16_t YAW10[3][PANELS] = {{0, 0, 0}, {-350, 200, 350}, {250, -200, -250}};
constexpr uint8_t AMBER[3] = {24, 150, 6};
constexpr uint8_t TRAVEL_STEP10[3] = {6, 8, 35};  // 30, 40, 175 degrees/s nominal
constexpr uint8_t LIGHT_STEP[3] = {4, 4, 10};     // Red-channel units per 20 ms

inline const char* modeName(Mode mode) {
  return mode == FITTING ? "FITTING" : (mode == PRIVATE ? "PRIVATE" : "IDLE");
}

// Called only with a valid distance. Current mode preserves the two dead bands.
inline Mode requestedMode(Mode current, uint16_t mm) {
  if (mm <= 100) return PRIVATE;
  if (current == PRIVATE && mm < 140) return PRIVATE;
  if (mm >= 400) return IDLE;
  if (current == IDLE && mm > 350) return IDLE;
  return FITTING;
}

struct Controller {
  Mode mode = IDLE;
  Mode pending = IDLE;
  uint8_t votes = 0, misses = 0;
  int16_t yaw10[PANELS] = {0, 0, 0};
  int16_t amber = AMBER[IDLE];

  void sample(uint16_t mm) {
    // Zero = no echo; 1000 mm is the intended installation's usable range.
    if (mm < 20 || mm > 1000) {
      votes = 0;
      if (misses < 8) ++misses;
      if (misses == 8) mode = pending = IDLE;
      return;
    }
    misses = 0;
    const Mode candidate = requestedMode(mode, mm);
    if (candidate != pending) { pending = candidate; votes = 0; }
    if (votes < 2) ++votes;
    if (votes == 2) mode = pending;
  }

  static int16_t approach(int16_t value, int16_t goal, uint8_t step) {
    if (goal - value > step) return value + step;
    if (value - goal > step) return value - step;
    return goal;
  }

  void frame() {  // Called every 20 ms; no overshoot when a destination changes.
    for (uint8_t i = 0; i < PANELS; ++i)
      yaw10[i] = approach(yaw10[i], YAW10[mode][i], TRAVEL_STEP10[mode]);
    amber = approach(amber, AMBER[mode], LIGHT_STEP[mode]);
  }
};
}  // namespace iris
