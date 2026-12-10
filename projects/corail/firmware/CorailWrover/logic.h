#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include "config.h"

namespace Logic {
struct ServoTargets { uint8_t first, second; };

// Les mesures arrivent seulement a chaque nouvel echo, jamais a chaque loop.
// Entre40 et60cm on conserve l'etat; un echo absent expire apres500ms.
class ProximityLatch {
 public:
  void reset() { near_ = seen_ = false; }
  void sample(float cm, uint32_t now, float nearCm, float farCm) {
    if (!isfinite(cm) || cm <= 0) return;
    seen_ = true; lastValid_ = now;
    if (cm < nearCm) near_ = true;
    else if (cm > farCm) near_ = false;
  }
  bool active(uint32_t now, uint32_t graceMs) {
    if (!seen_ || uint32_t(now - lastValid_) >= graceMs) {
      near_ = false; return false;
    }
    return near_;
  }
 private:
  bool near_ = false, seen_ = false;
  uint32_t lastValid_ = 0;
};
inline ServoTargets proximityTargets(bool near, uint8_t center, uint8_t excursion) {
  return near ? ServoTargets{uint8_t(center + excursion), uint8_t(center - excursion)}
              : ServoTargets{center, center};
}
inline uint8_t intensityLevel(uint16_t raw, uint16_t deadzone) {
  if (raw <= deadzone || deadzone >= 4094) return 0;
  if (raw > 4095) raw = 4095;
  return uint8_t(1UL + (uint32_t(raw) - deadzone - 1UL) * 254UL / (4094UL - deadzone));
}
inline uint8_t lightBand(uint16_t raw) { return raw < 1365 ? 0 : raw < 2730 ? 1 : 2; }

// La rampe reste dans le firmware. Le maintien ne commence que lorsque les
// deux positions LOGICIELLES ont atteint le centre ; aucune mesure physique.
class ServoCentering {
 public:
  void start() { active_ = true; holding_ = false; }
  void cancel() { active_ = holding_ = false; }
  bool active() const { return active_; }
  bool update(uint32_t now, bool bothAtCenter, uint32_t holdMs) {
    if (!active_) return false;
    if (!bothAtCenter) { holding_ = false; return true; }
    if (!holding_) { holding_ = true; holdStarted_ = now; }
    // Soustraction unsigned : valable quand millis() deborde.
    if (uint32_t(now - holdStarted_) >= holdMs) active_ = false;
    return active_;
  }
 private:
  bool active_ = false, holding_ = false;
  uint32_t holdStarted_ = 0;
};

enum class ButtonEvent : uint8_t { NONE, SHORT_PRESS, LONG_PRESS };

// Filtrage d'un bouton actif bas. Les appels utilisent "pressed" (LOW=true).
// Un demarrage bouton maintenu n'emet rien : attendre un relachement stable.
class BootButton {
 public:
  void reset(uint32_t now, bool pressed) {
    rawPressed_ = stablePressed_ = pressed;
    rawSince_ = now; pressedAt_ = now;
    ready_ = tracking_ = longSent_ = false;
  }
  ButtonEvent update(bool pressed, uint32_t now,
                     uint16_t debounceMs = 35, uint16_t longMs = 1200) {
    if (pressed != rawPressed_) { rawPressed_ = pressed; rawSince_ = now; }
    if (!ready_) {
      if (!rawPressed_ && uint32_t(now - rawSince_) >= debounceMs) {
        ready_ = true; stablePressed_ = tracking_ = false;
      }
      return ButtonEvent::NONE;
    }
    if (rawPressed_ != stablePressed_ && uint32_t(now - rawSince_) >= debounceMs) {
      stablePressed_ = rawPressed_;
      if (stablePressed_) {
        tracking_ = true; longSent_ = false; pressedAt_ = now;
      } else {
        const bool hadPress = tracking_;
        tracking_ = false;
        if (hadPress && !longSent_) {
          // rawSince_ = debut du relachement, hors delai anti-rebond final.
          if (uint32_t(rawSince_ - pressedAt_) >= longMs) {
            longSent_ = true;
            return ButtonEvent::LONG_PRESS;
          }
          return ButtonEvent::SHORT_PRESS;
        }
      }
    }
    if (tracking_ && stablePressed_ && rawPressed_ && !longSent_ &&
        uint32_t(now - pressedAt_) >= longMs) {
      longSent_ = true;
      return ButtonEvent::LONG_PRESS;
    }
    return ButtonEvent::NONE;
  }
 private:
  bool rawPressed_ = false, stablePressed_ = false, ready_ = false;
  bool tracking_ = false, longSent_ = false;
  uint32_t rawSince_ = 0, pressedAt_ = 0;
};
// Indices du firmware : TEST0 (USB), DEMO1, INTERACTIF2, REPOS3.
// Le parcours public ne propose pas TEST ; un appui depuis TEST va a DEMO.
inline uint8_t nextModeIndex(uint8_t current) {
  switch (current) {
    case 0: case 3: return 1;
    case 1: return 2;
    default: return 3;
  }
}

inline uint16_t piezoFrequency(uint16_t raw, uint16_t deadzone) {
  if (raw <= deadzone || deadzone >= 4094) return 0;
  if (raw > 4095) raw = 4095;
  const uint32_t firstAudible = uint32_t(deadzone) + 1;
  return uint16_t(150 + (uint32_t(raw) - firstAudible) * 1850 / (4095 - firstAudible));
}
// Classes de forme reconnues par le modele camera, sans mesure de vitesse.
// NONE couvre aussi les resultats faibles, inconnus ou perimes.
enum class Gesture : uint8_t { NONE, PALM, FIST };
struct GestureFrame { Gesture gesture; uint16_t confidence; };

// Une seule variation coloree500ms a l'entree, puis bleu/rouge fixes.
// Les trames repetees d'une meme classe ne relancent pas l'accent.
class GestureAccent {
 public:
  void reset() { seen_ = false; }
  uint8_t level(Gesture gesture, uint32_t now) {
    if (!seen_ || gesture != previous_) {
      seen_ = true; previous_ = gesture; started_ = now;
    }
    if (gesture == Gesture::NONE) return 255;
    const uint32_t age = uint32_t(now - started_);
    if (age < 200) return uint8_t(255 - age * 175UL / 200);
    if (age < 500) return uint8_t(80 + (age - 200) * 175UL / 300);
    return 255;
  }
 private:
  bool seen_ = false;
  Gesture previous_ = Gesture::NONE;
  uint32_t started_ = 0;
};

inline const char *gestureName(Gesture value) {
  switch (value) {
    case Gesture::PALM: return "PALM";
    case Gesture::FIST: return "FIST";
    default: return "NONE";
  }
}

inline const char *gestureDisplayName(Gesture value) {
  if (value == Gesture::PALM) return "OUVERTE";
  if (value == Gesture::FIST) return "FERMEE";
  return "MULTI";
}

inline bool integer(const char *text, unsigned minimum, unsigned maximum,
                    unsigned &value) {
  if (!text || !*text) return false;
  unsigned n = 0;
  for (const char *p = text; *p; ++p) {
    if (*p < '0' || *p > '9') return false;
    const unsigned digit = unsigned(*p - '0');
    if (digit > maximum || n > (maximum - digit) / 10U) return false;
    n = n * 10U + digit;
  }
  if (n < minimum || n > maximum) return false;
  value = n;
  return true;
}

inline bool parseGesture(const char *line, GestureFrame &out) {
  if (!line || strncmp(line, "G,", 2) != 0 || strlen(line) >= 40) return false;
  const char *separator = strchr(line + 2, ',');
  if (!separator || strchr(separator + 1, ',')) return false;
  const size_t length = size_t(separator - (line + 2));
  Gesture gesture;
  if (length == 4 && strncmp(line + 2, "PALM", 4) == 0) gesture = Gesture::PALM;
  else if (length == 4 && strncmp(line + 2, "FIST", 4) == 0) gesture = Gesture::FIST;
  else if (length == 4 && strncmp(line + 2, "NONE", 4) == 0) gesture = Gesture::NONE;
  else return false;
  unsigned confidence;
  if (!integer(separator + 1, 0, 1000, confidence)) return false;
  out = {gesture, uint16_t(confidence)};
  return true;
}

struct GestureState {
  GestureFrame frame{Gesture::NONE, 0};
  uint32_t at = 0;
  bool seen = false;
  void accept(GestureFrame next, uint32_t now) { frame = next; at = now; seen = true; }
  Gesture effective(uint32_t now, uint32_t timeout, uint16_t minimum) const {
    return !seen || uint32_t(now - at) > timeout || frame.confidence < minimum
      ? Gesture::NONE : frame.gesture;
  }
  void clear() { seen = false; frame = {Gesture::NONE, 0}; }
};

// Les numeros de corail designent les 16 positions du tableau. La table
// Config::LED_CORALS definit l'ordre des blocs physiques depuis DIN.
constexpr uint16_t firstPixel(uint8_t coral) {
  for (uint8_t block = 0; block < Config::LED_CORAL_COUNT; ++block)
    if (Config::LED_CORALS[block] == coral)
      return uint16_t(block) * Config::PIXELS_PER_CORAL;
  return Config::NO_PIXEL;
}
constexpr bool hasLed(uint8_t coral) { return firstPixel(coral) != Config::NO_PIXEL; }
constexpr bool aiCoral(uint8_t coral) {
  return hasLed(coral) && coral != 2 && coral != 4 &&
         coral != 6 && coral != 9 && coral != 11 && coral != 15;
}
constexpr bool validLedLayout() {
  if (Config::LED_CORAL_COUNT == 0 || Config::PIXELS_PER_CORAL == 0) return false;
  for (uint8_t i = 0; i < Config::LED_CORAL_COUNT; ++i) {
    if (Config::LED_CORALS[i] == 0 || Config::LED_CORALS[i] > Config::CORAL_COUNT) return false;
    for (uint8_t j = 0; j < i; ++j)
      if (Config::LED_CORALS[i] == Config::LED_CORALS[j]) return false;
  }
  return true;
}
static_assert(validLedLayout(), "Ordre LED : numeros valides et uniques requis");
static_assert(Config::LED_CORAL_COUNT == Config::CORAL_COUNT &&
              Config::PIXEL_COUNT == 48,
              "Montage attendu : 16 blocs de3 LED");
static_assert(hasLed(2) && hasLed(4) && hasLed(6) && hasLed(9) && hasLed(11) && hasLed(15),
              "Les six sorties locales doivent conserver leurs LED");
inline uint8_t ldrMaximum(uint16_t raw) {
  return uint8_t(5U + (raw > 4095 ? 4095 : raw) * 95UL / 4095UL);
}
}  // namespace Logic
