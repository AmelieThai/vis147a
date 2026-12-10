#ifndef STORM_LOGIC_UNO_H
#define STORM_LOGIC_UNO_H
#include <stdint.h>

namespace storm_uno {

enum Mode : uint8_t { REPOS = 0, ARC_EN_CIEL = 1, ORAGE = 2 };
struct Pixel { uint8_t r, g, b; };
struct Outputs { Pixel pixels[8]; uint16_t soundHz; };

class Controller {
 public:
  Mode mode = REPOS;
  bool armed = false, micHigh = false;
  uint16_t potFiltered = 0, micRaw = 0;
  Outputs out = {};

  void begin(uint32_t now, uint16_t pot, uint16_t microphone) {
    potFiltered = limit(pot);
    micRaw = limit(microphone);
    micHigh = micRaw >= 410;
    sampledAt = animationAt = now;
    huePhase = 0;
    hasClap = audioTailActive = false;
    stop(now);
  }

  void stop(uint32_t now) {
    const bool sounded = out.soundHz != 0;
    armed = false;
    mode = REPOS;
    animationAt = now;
    micReadyForEdge = false;
    quiet();
    trackAudioEnd(sounded, now);
  }

  bool flashActive() const { return glow; }

  void update(uint32_t now, uint16_t potRaw, uint16_t microphoneRaw) {
    if (now - sampledAt < 10) return;
    sampledAt = now;
    const bool sounded = out.soundHz != 0;
    potRaw = limit(potRaw);
    micRaw = limit(microphoneRaw);
    potFiltered = smooth(potFiltered, potRaw);
    if (audioTailActive && now - audioStoppedAt >= 200U) audioTailActive = false;
    if (hasClap && now - clapAt >= 1500U) hasClap = false;

    // No microphone filter: the C3's50ms pulse is sampled every10ms.
    const bool previouslyHigh = micHigh;
    if (micRaw >= 410) micHigh = true;
    else if (micRaw <= 200) micHigh = false;
    if (!micHigh) micReadyForEdge = true;
    bool micEdge = false;
    if (micHigh && !previouslyHigh) {
      micEdge = micReadyForEdge;
      micReadyForEdge = false;  // Consume rejected/busy edges, never queue one.
    }

    if (!armed) {
      if (potRaw <= 64 && potFiltered <= 96) armed = true;
      animationAt = now;
      quiet();
      trackAudioEnd(sounded, now);
      return;
    }

    // The physical GND end always wins, even during a storm or a clap edge.
    if (potRaw <= 48) {
      mode = REPOS;
      animationAt = now;
      micReadyForEdge = false;
      quiet();
      trackAudioEnd(sounded, now);
      return;
    }
    bool enteredRainbow = false;
    if (mode == REPOS) {
      if (potRaw >= 80 && potFiltered >= 80) {
        mode = ARC_EN_CIEL;
        animationAt = now;
        micReadyForEdge = false;
        enteredRainbow = true;
      } else {
        animationAt = now;
        quiet();
        trackAudioEnd(sounded, now);
        return;
      }
    }
    if (mode == ORAGE && now - stormAt >= 3000U) mode = ARC_EN_CIEL;
    if (micEdge && !enteredRainbow && mode == ARC_EN_CIEL && !sounded &&
        !audioTailActive && !hasClap) {
      mode = ORAGE;
      stormAt = clapAt = now;
      hasClap = true;
    }

    const uint16_t interval = static_cast<uint16_t>(80UL - 72UL * potFiltered / 1023UL);
    const uint32_t steps = (now - animationAt) / interval;
    if (steps) {
      huePhase = static_cast<uint8_t>(huePhase + static_cast<uint8_t>(steps));
      animationAt += steps * interval;
    }
    render(now);
    trackAudioEnd(sounded, now);
  }

 private:
  uint32_t sampledAt = 0, animationAt = 0, stormAt = 0, clapAt = 0, audioStoppedAt = 0;
  uint8_t huePhase = 0;
  bool micReadyForEdge = false, hasClap = false, audioTailActive = false, glow = false;

  static uint16_t limit(uint16_t value) { return value > 1023 ? 1023 : value; }
  static uint16_t smooth(uint16_t previous, uint16_t raw) {
    const int16_t delta = static_cast<int16_t>(raw) - static_cast<int16_t>(previous);
    return static_cast<uint16_t>(static_cast<int16_t>(previous) +
      (delta >= 0 ? (delta + 3) / 4 : (delta - 3) / 4));
  }
  static Pixel wheel(uint8_t hue) {
    const uint16_t position = static_cast<uint16_t>(hue) * 6U;
    const uint8_t rising = static_cast<uint8_t>(position);
    const uint8_t falling = 255U - rising;
    switch (position >> 8) {
      case 0: return Pixel{255, rising, 0};
      case 1: return Pixel{falling, 255, 0};
      case 2: return Pixel{0, 255, rising};
      case 3: return Pixel{0, falling, 255};
      case 4: return Pixel{rising, 0, 255};
      default: return Pixel{255, 0, falling};
    }
  }
  static uint8_t whiten(uint8_t color, uint8_t alpha) {
    return static_cast<uint8_t>((static_cast<uint32_t>(color) * (255U - alpha) +
      255UL * alpha) / 255U);
  }
  void quiet() { out = Outputs{}; glow = false; }
  void trackAudioEnd(bool sounded, uint32_t now) {
    if (sounded && !out.soundHz) { audioStoppedAt = now; audioTailActive = true; }
  }
  void render(uint32_t now) {
    out.soundHz = 0;
    glow = false;
    const uint8_t baseHue = static_cast<uint8_t>(255UL * potFiltered / 1023UL + huePhase);
    for (uint8_t index = 0; index < 8; ++index)
      out.pixels[index] = wheel(static_cast<uint8_t>(baseHue + index * 32U));
    if (mode != ORAGE) return;
    const uint16_t phase = static_cast<uint16_t>((now - stormAt) % 1000UL);
    glow = phase < 240U;
    if (glow) {
      const uint8_t alpha = static_cast<uint8_t>((240U - phase) * 255U / 240U);
      for (uint8_t index = 0; index < 8; ++index) {
        Pixel &pixel = out.pixels[index];
        pixel.r = whiten(pixel.r, alpha);
        pixel.g = whiten(pixel.g, alpha);
        pixel.b = whiten(pixel.b, alpha);
      }
      if (phase < 160U) out.soundHz = 650U + (phase % 45U) * 10U;
    }
  }
};

}  // namespace storm_uno
#endif
