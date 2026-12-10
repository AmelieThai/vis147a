#include <assert.h>
#include <stdio.h>
#include <math.h>
#include "../config.h"
#include "../logic.h"

int main() {
  using namespace Logic;
  const uint32_t stateBases[] = {0, UINT32_MAX - 250};
  const float invalidDistances[] = {-1.0f, 0.0f, NAN, INFINITY};
  // Deux etats de proximite : hysteresis stricte40/60, absenceecho500ms,
  // reinitialisation et debordementmillis. Echantillonnage separe du rendu.
  for (uint32_t base : stateBases) {
    ProximityLatch near;
    assert(!near.active(base, 500));
    near.sample(40, base, 40, 60); assert(!near.active(base, 500));
    near.sample(39.9f, base, 40, 60); assert(near.active(base, 500));
    near.sample(50, base + 10, 40, 60); assert(near.active(base + 10, 500));
    near.sample(60, base + 20, 40, 60); assert(near.active(base + 20, 500));
    near.sample(60.1f, base + 30, 40, 60); assert(!near.active(base + 30, 500));
    near.sample(40, base + 40, 40, 60); assert(!near.active(base + 40, 500));
    near.sample(20, base + 50, 40, 60); assert(near.active(base + 50, 500));
    for (float invalid : invalidDistances) near.sample(invalid, base + 200, 40, 60);
    assert(near.active(base + 549, 500));
    assert(!near.active(base + 550, 500));
    near.sample(50, base + 551, 40, 60); assert(!near.active(base + 551, 500));
    near.sample(20, base + 552, 40, 60); assert(near.active(base + 552, 500));
    near.reset(); assert(!near.active(base + 552, 500));
  }
  const auto nearTarget = proximityTargets(true, Config::SERVO_CENTER, Config::SERVO_EXCURSION);
  const auto farTarget = proximityTargets(false, Config::SERVO_CENTER, Config::SERVO_EXCURSION);
  assert(nearTarget.first == 135 && nearTarget.second == 45);
  assert(farTarget.first == 90 && farTarget.second == 90);
  assert(lightBand(0) == 0 && lightBand(1364) == 0);
  assert(lightBand(1365) == 1 && lightBand(2729) == 1);
  assert(lightBand(2730) == 2 && lightBand(4095) == 2);
  assert(intensityLevel(0, 100) == 0 && intensityLevel(100, 100) == 0);
  assert(intensityLevel(101, 100) == 1 && intensityLevel(4095, 100) == 255);
  assert(intensityLevel(65535, 100) == 255);
  GestureAccent accent;
  for (uint32_t base : stateBases) {
    accent.reset();
    assert(accent.level(Gesture::PALM, base) == 255);
    assert(accent.level(Gesture::PALM, base + 200) == 80);
    assert(accent.level(Gesture::PALM, base + 500) == 255);
    assert(accent.level(Gesture::PALM, base + 1000) == 255);
    assert(accent.level(Gesture::FIST, base + 1000) == 255);
    assert(accent.level(Gesture::FIST, base + 1200) == 80);
    assert(accent.level(Gesture::NONE, base + 1201) == 255);
  }
  // Aucune expiration pendant la rampe : maintenir1s une fois les DEUX
  // positions logicielles au centre. Arret et redemarrage effacent le delai.
  ServoCentering centering;
  assert(!centering.active() && !centering.update(100, false, 1000));
  centering.start();
  assert(centering.active() && centering.update(100, false, 1000));
  assert(centering.update(3000, false, 1000));
  assert(centering.update(4000, true, 1000));
  assert(centering.update(4999, true, 1000));
  assert(!centering.update(5000, true, 1000));
  assert(!centering.active() && !centering.update(6000, false, 1000));
  centering.start();
  assert(centering.update(10000, true, 1000));
  centering.cancel();
  assert(!centering.active() && !centering.update(10999, true, 1000));
  centering.start();
  assert(centering.update(20000, true, 1000));
  assert(centering.update(20500, false, 1000));
  assert(centering.update(21000, true, 1000));
  assert(centering.update(21999, true, 1000));
  assert(!centering.update(22000, true, 1000));
  // Le delai non bloquant reste valable lorsque millis() revient a zero.
  const uint32_t centerStarts[] = {0, UINT32_MAX - 500};
  for (uint32_t began : centerStarts) {
    centering.start();
    assert(centering.update(began, true, Config::SERVO_CENTER_HOLD_MS));
    assert(centering.update(began + 999, true, Config::SERVO_CENTER_HOLD_MS));
    assert(!centering.update(began + 1000, true, Config::SERVO_CENTER_HOLD_MS));
    assert(!centering.update(began + 5000, true, Config::SERVO_CENTER_HOLD_MS));
  }
  // La zone morte donne un vrai silence au minimum, puis une hauteur monotone.
  assert(piezoFrequency(0, Config::PIEZO_DEADZONE_ADC) == 0);
  assert(piezoFrequency(100, Config::PIEZO_DEADZONE_ADC) == 0);
  assert(piezoFrequency(101, Config::PIEZO_DEADZONE_ADC) == 150);
  assert(piezoFrequency(4095, Config::PIEZO_DEADZONE_ADC) == 2000);
  assert(piezoFrequency(65535, Config::PIEZO_DEADZONE_ADC) == 2000);
  uint16_t previousFrequency = 0;
  for (uint16_t raw = 0; raw <= 4095; ++raw) {
    const uint16_t frequency = piezoFrequency(raw, Config::PIEZO_DEADZONE_ADC);
    assert(frequency >= previousFrequency && frequency <= 2000);
    assert(raw <= Config::PIEZO_DEADZONE_ADC ? frequency == 0 : frequency >= 150);
    previousFrequency = frequency;
  }
  GestureFrame frame;
  assert(parseGesture("G,PALM,900", frame) && frame.gesture == Gesture::PALM && frame.confidence == 900);
  assert(parseGesture("G,FIST,600", frame) && frame.gesture == Gesture::FIST && frame.confidence == 600);
  assert(strcmp(gestureName(Gesture::PALM), "PALM") == 0);
  assert(strcmp(gestureName(Gesture::FIST), "FIST") == 0);
  assert(strcmp(gestureDisplayName(Gesture::PALM), "OUVERTE") == 0);
  assert(strcmp(gestureDisplayName(Gesture::FIST), "FERMEE") == 0);
  assert(strcmp(gestureDisplayName(Gesture::NONE), "MULTI") == 0);
  assert(parseGesture("G,NONE,0", frame) && frame.confidence == 0);
  const char *badLines[] = {"G,PALM,-1", "G,PALM,1001", "G,PALM,900,1", "G,PALM,", "G,FIST,99999999999999999", "G,FIST, 900",
                          "G,FIST,NaN", "G,PALMX,900", "G,palm,900", "G,FIST,900 ",
                          "G,FAST,900", "G,SLOW,900", "G,FIVE,900", "G,TWO,900", "G,LIKE,900"};
  for (const char *bad : badLines)
    assert(!parseGesture(bad, frame));
  GestureState state;
  state.accept({Gesture::PALM, 600}, 100);
  assert(state.effective(2100, 2000, 600) == Gesture::PALM);
  assert(state.effective(2101, 2000, 600) == Gesture::NONE);
  state.accept({Gesture::FIST, 599}, 100);
  assert(state.effective(101, 2000, 600) == Gesture::NONE);
  state.accept({Gesture::FIST, 900}, UINT32_MAX - 100);
  assert(state.effective(100, 2000, 600) == Gesture::FIST);
  state.accept({Gesture::FIST, 900}, 100);
  assert(state.effective(2100, 2000, 600) == Gesture::FIST);
  assert(state.effective(2101, 2000, 600) == Gesture::NONE);
  state.accept({Gesture::PALM, 599}, 100);
  assert(state.effective(101, 2000, 600) == Gesture::NONE);
  state.accept({Gesture::PALM, 900}, UINT32_MAX - 100);
  assert(state.effective(100, 2000, 600) == Gesture::PALM);
  state.clear(); // meme logique d'effacement que STOP/REPOS
  assert(state.effective(101, 2000, 600) == Gesture::NONE);
  // Les seize sections occupent chacune trois pixels, sans chevauchement ni
  // trou. Les coraux C01, C05 et C14 ont retrouve leurs vrais blocs.
  assert(Config::CORAL_COUNT == 16 && Config::LED_CORAL_COUNT == 16 && Config::PIXEL_COUNT == 48);
  const uint8_t expectedCorals[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
  const uint16_t expectedFirst[] = {0, 3, 6, 9, 12, 15, 18, 21, 24, 27, 30, 33, 36, 39, 42, 45};
  bool covered[48] = {};
  unsigned count = 0;
  for (unsigned block = 0; block < 16; ++block) {
    const uint8_t cell = expectedCorals[block];
    assert(Config::LED_CORALS[block] == cell && firstPixel(cell) == expectedFirst[block]);
    assert(hasLed(cell));
    if (aiCoral(cell)) ++count;
    for (unsigned offset = 0; offset < 3; ++offset) {
      const unsigned pixel = firstPixel(cell) + offset;
      assert(pixel < 48 && !covered[pixel]); covered[pixel] = true;
    }
  }
  for (bool pixel : covered) assert(pixel);
  assert(firstPixel(1) == 0 && firstPixel(5) == 12 && firstPixel(14) == 39);
  assert(firstPixel(16) + 2 == 47 && count == 10);
  const uint8_t noLed[] = {0, 17, 255};
  for (uint8_t cell : noLed)
    assert(firstPixel(cell) == Config::NO_PIXEL && !hasLed(cell) && !aiCoral(cell));
  const uint8_t aiCells[] = {1, 3, 5, 7, 8, 10, 12, 13, 14, 16};
  for (uint8_t cell : aiCells) assert(aiCoral(cell));
  const uint8_t localCells[] = {2, 4, 6, 9, 11, 15};
  for (uint8_t cell : localCells) assert(hasLed(cell) && !aiCoral(cell));
  assert(ldrMaximum(0) == 5 && ldrMaximum(4095) == 100);
  // BOOT maintenu au lancement : aucune action, meme apres plusieurs secondes.
  BootButton held;
  held.reset(0, true);
  assert(held.update(true, 35) == ButtonEvent::NONE);
  assert(held.update(true, 2500) == ButtonEvent::NONE);
  assert(held.update(false, 2501) == ButtonEvent::NONE);
  assert(held.update(false, 2535) == ButtonEvent::NONE); // 34ms : pas pret
  assert(held.update(false, 2536) == ButtonEvent::NONE); // pret, pas de faux clic
  assert(held.update(true, 2600) == ButtonEvent::NONE);
  assert(held.update(true, 2635) == ButtonEvent::NONE);
  assert(held.update(false, 2700) == ButtonEvent::NONE);
  assert(held.update(false, 2735) == ButtonEvent::SHORT_PRESS);
  assert(held.update(false, 3000) == ButtonEvent::NONE);

  // Rebonds a la pression ET a la relache : un seul appui court valide.
  BootButton bouncing;
  bouncing.reset(0, false);
  assert(bouncing.update(false, 35) == ButtonEvent::NONE);
  assert(bouncing.update(true, 100) == ButtonEvent::NONE);
  assert(bouncing.update(false, 110) == ButtonEvent::NONE);
  assert(bouncing.update(true, 120) == ButtonEvent::NONE);
  assert(bouncing.update(true, 150) == ButtonEvent::NONE);
  assert(bouncing.update(true, 155) == ButtonEvent::NONE);
  assert(bouncing.update(false, 200) == ButtonEvent::NONE);
  assert(bouncing.update(true, 210) == ButtonEvent::NONE);
  assert(bouncing.update(false, 220) == ButtonEvent::NONE);
  assert(bouncing.update(false, 254) == ButtonEvent::NONE);
  assert(bouncing.update(false, 255) == ButtonEvent::SHORT_PRESS);
  assert(bouncing.update(false, 400) == ButtonEvent::NONE);

  // Appui long : un seul evenement, aucun court supplementaire au relachement.
  // Le meme scenario est joue au debordement du compteur millis().
  const uint32_t buttonBases[] = {0, UINT32_MAX - 200};
  for (uint32_t base : buttonBases) {
    BootButton button;
    button.reset(base, false);
    assert(button.update(false, base + 35) == ButtonEvent::NONE);
    assert(button.update(true, base + 100) == ButtonEvent::NONE);
    assert(button.update(true, base + 135) == ButtonEvent::NONE);
    assert(button.update(true, base + 1334) == ButtonEvent::NONE);
    assert(button.update(true, base + 1335) == ButtonEvent::LONG_PRESS);
    assert(button.update(true, base + 5000) == ButtonEvent::NONE);
    assert(button.update(false, base + 5001) == ButtonEvent::NONE);
    assert(button.update(false, base + 5036) == ButtonEvent::NONE);
    assert(button.update(true, base + 5100) == ButtonEvent::NONE);
    assert(button.update(true, base + 5135) == ButtonEvent::NONE);
    assert(button.update(false, base + 5200) == ButtonEvent::NONE);
    assert(button.update(false, base + 5235) == ButtonEvent::SHORT_PRESS);
  }
  // Limite exacte sur la duree stable de pression (hors debounce de relache).
  const uint32_t durations[] = {1199, 1200};
  for (uint32_t duration : durations) {
    BootButton limit;
    limit.reset(0, false); limit.update(false, 35);
    limit.update(true, 100); limit.update(true, 135);
    limit.update(false, 135 + duration);
    assert(limit.update(false, 170 + duration) ==
           (duration == 1199 ? ButtonEvent::SHORT_PRESS : ButtonEvent::LONG_PRESS));
  }
  // Un temps long ecoule entre deux echantillons reste un LONG, pas un court.
  BootButton sparse;
  sparse.reset(0, false); sparse.update(false, 35);
  sparse.update(true, 100); sparse.update(true, 135);
  sparse.update(false, 1500);
  assert(sparse.update(false, 1535) == ButtonEvent::LONG_PRESS);
  assert(sparse.update(false, 1600) == ButtonEvent::NONE);
  assert(nextModeIndex(0) == 1 && nextModeIndex(1) == 2 &&
         nextModeIndex(2) == 3 && nextModeIndex(3) == 1);
  uint8_t publicMode = 3;
  for (unsigned cycle = 0; cycle < 20; ++cycle) {
    publicMode = nextModeIndex(publicMode); assert(publicMode == 1);
    publicMode = nextModeIndex(publicMode); assert(publicMode == 2);
    publicMode = nextModeIndex(publicMode); assert(publicMode == 3);
  }
  assert(nextModeIndex(255) == 3); // etat inconnu : repos
  puts("PASS proximite2etats40/60, hysteresis/grace500ms/rollover, accent500ms, intensite0..255, LDR3paliers, centrage1s/rollover, son muet0..100 puis150..2000 + parser/timeout/STOP/mapping16blocs48pixels, C01/C05/C14 retablis, 10IA/6locaux + BOOT initial, anti-rebond35ms, court/long1.2s, un seul evenement, rollover, cycle public3modes");
}
