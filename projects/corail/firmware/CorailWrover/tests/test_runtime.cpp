#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "stubs/Arduino.h"

// Arduino genere ces declarations dans le build embarque.
void enableProximityServos();
void enableSound();
#include "../CorailWrover.ino"

void send(const char *line) {
  char text[80];
  assert(strlen(line) < sizeof(text));
  strcpy(text, line); command(text);
}
void advance(uint32_t ms) {
  const uint32_t started = fakeNow;
  while (uint32_t(fakeNow - started) < ms) { fakeNow += 25; loop(); }
}
void shortBoot() {
  fakeDigital[Config::MODE_BUTTON_PIN] = LOW; advance(80);
  fakeDigital[Config::MODE_BUTTON_PIN] = HIGH; advance(80);
}
void outputsOff() {
  assert(!servoAttached[0] && !servoAttached[1] && !proximityMotion);
  assert(!soundEnabled && !piezoAttached && !servoCentering.active());
}

int main() {
  for (auto &pin : fakeDigital) pin = HIGH;
  setup();
  assert(mode == Mode::REPOS); outputsOff();
  assert(leds.numPixels() == 48);
  assert(potsEnabled && ldrEnabled && distanceEnabled && oledEnabled && buttonEnabled && uartEnabled);
  const unsigned initialBlack = fakeLedShows;
  advance(1000);
  assert(fakeLedShows == initialBlack); // aucun renvoi de noir periodique

  // Vrai trajet bouton du sketch : REPOS -> DEMO -> INTERACTIF -> REPOS.
  shortBoot(); assert(mode == Mode::DEMO); outputsOff();
  shortBoot(); assert(mode == Mode::INTERACTIF);
  assert(servoAttached[0] && servoAttached[1] && proximityMotion && soundEnabled && piezoAttached);
  shortBoot(); assert(mode == Mode::REPOS); outputsOff();
  const unsigned stoppedBlack = fakeLedShows;
  advance(1000); assert(fakeLedShows == stoppedBlack);

  // Les arrets USB ne sont pas annules par les appels repetes a loop().
  send("INTERACTIF"); send("SERVO OFF"); send("SON OFF");
  advance(3000); assert(mode == Mode::INTERACTIF); outputsOff();
  send("INTERACTIF"); // nouvelle entree explicite : rearmer est demande
  assert(servoAttached[0] && servoAttached[1] && soundEnabled);
  const char *exitModes[] = {"TEST", "DEMO", "REPOS", "STOP"};
  for (const char *exit : exitModes) {
    send("INTERACTIF"); send(exit); outputsOff();
  }

  // Appui long : arret immediat puis aucun evenement court au relachement.
  send("INTERACTIF");
  fakeDigital[Config::MODE_BUTTON_PIN] = LOW; advance(1350);
  assert(mode == Mode::REPOS); outputsOff();
  fakeDigital[Config::MODE_BUTTON_PIN] = HIGH; advance(100);
  assert(mode == Mode::REPOS); outputsOff();

  // DEMO couvre les48pixels, y compris le dernier bloc C16, sans trou.
  send("DEMO"); render(fakeNow);
  for (unsigned pixel = 0; pixel < 48; ++pixel) assert(leds.getPixelColor(pixel) != 0);
  const unsigned beforeAbsent = fakeLedShows;
  uint32_t beforeColors[48];
  for (unsigned pixel = 0; pixel < 48; ++pixel) beforeColors[pixel] = leds.getPixelColor(pixel);
  // Les IDs invalides ne peuvent modifier aucun bloc voisin.
  const uint8_t absent[] = {0, 17, 255};
  for (uint8_t cell : absent) coral(cell, 255, 255, 255);
  for (unsigned pixel = 0; pixel < 48; ++pixel) assert(leds.getPixelColor(pixel) == beforeColors[pixel]);
  assert(fakeLedShows == beforeAbsent);
  // Les trois sections retablies ecrivent exactement leurs trois pixels et
  // laissent tous les autres blocs intacts.
  const uint8_t restored[] = {1, 5, 14};
  for (uint8_t cell : restored) {
    render(fakeNow);
    for (unsigned pixel = 0; pixel < 48; ++pixel) beforeColors[pixel] = leds.getPixelColor(pixel);
    coral(cell, 1, 2, 3);
    const unsigned first = Logic::firstPixel(cell);
    for (unsigned pixel = 0; pixel < 48; ++pixel)
      assert(leds.getPixelColor(pixel) == (pixel >= first && pixel < first + 3 ? 0x010203 : beforeColors[pixel]));
  }
  const unsigned beforeInvalidPixel = fakeLedShows;
  send("PIXEL=48,255,0,0"); // index hors ruban : rejet avant changement de mode
  assert(mode == Mode::DEMO && fakeLedShows == beforeInvalidPixel);
  send("PIXEL=47,0,255,0"); assert(leds.getPixelColor(47) == 0x00FF00);
  outputsOff();

  // Le rendu TEST doit conserver le pixel manuel.
  send("PIXEL=0,255,0,0");
  const unsigned pixelShows = fakeLedShows;
  assert(leds.getPixelColor(0) != 0); advance(200);
  assert(leds.getPixelColor(0) != 0 && fakeLedShows == pixelShows);

  // Chemin reel de centrage/proximite : la course est plus ample et le retrait
  // de cible ramene les deux positions logicielles au centre.
  fakeEchoPulse = 800; // cible proche d'environ14cm, sans vrai capteur
  send("INTERACTIF"); advance(2500);
  assert(servoTarget[0] == 135 && servoTarget[1] == 45);
  assert(servoPosition[0] == 135 && servoPosition[1] == 45);
  fakeEchoPulse = 0; advance(1800);
  assert(servoPosition[0] == 90 && servoPosition[1] == 90);
  fakeAnalog[Config::POT_PINS[1]] = 100; advance(100);
  assert(fakeTone[Config::PIEZO_PIN] == 0);
  fakeAnalog[Config::POT_PINS[1]] = 101; advance(100);
  assert(fakeTone[Config::PIEZO_PIN] == 150);
  fakeAnalog[Config::POT_PINS[1]] = 4095; advance(100);
  assert(fakeTone[Config::PIEZO_PIN] == 2000);
  send("STOP"); outputsOff();

  // La nouvelle rampe rapide attend20ms, avance au plus6deg par mise a jour,
  // atteint les deux cibles dans160ms, sans depassement, puis revient au centre.
  send("TEST"); send("SERVO1=135"); send("SERVO2=45");
  lastServo = fakeNow;
  for (unsigned ms = 1; ms <= 160; ++ms) {
    const float previous0 = servoPosition[0], previous1 = servoPosition[1];
    ++fakeNow; actuators(fakeNow);
    assert(servoPosition[0] >= 90 && servoPosition[0] <= 135);
    assert(servoPosition[1] >= 45 && servoPosition[1] <= 90);
    assert(servoPosition[0] - previous0 <= 6.0f);
    assert(previous1 - servoPosition[1] <= 6.0f);
    if (ms < 20) assert(servoPosition[0] == 90 && servoPosition[1] == 90);
  }
  assert(servoPosition[0] == 135 && servoPosition[1] == 45);
  send("SERVO1=90"); send("SERVO2=90");
  for (unsigned ms = 0; ms < 160; ++ms) { ++fakeNow; actuators(fakeNow); }
  assert(servoPosition[0] == 90 && servoPosition[1] == 90);
  send("SERVO1=44"); send("SERVO2=136");
  assert(servoTarget[0] == 90 && servoTarget[1] == 90);
  send("STOP"); advance(1000); outputsOff();

  // Vrai capteur simule : proche20cm puis bande50cm, seuillointain61cm;
  // echos perdus ne relancent pas le delai et DIST OFF centre immediatement.
  fakeEchoPulse = 1166; //20cm
  send("INTERACTIF"); advance(1500);
  assert(servoTarget[0] == 135 && servoTarget[1] == 45);
  fakeEchoPulse = 2915; advance(500); //50cm conserve proche
  assert(servoTarget[0] == 135 && servoTarget[1] == 45);
  fakeEchoPulse = 3557; advance(500); //61cm centre
  assert(servoTarget[0] == 90 && servoTarget[1] == 90);
  fakeEchoPulse = 2915; advance(500); //50cm conserve loin
  assert(servoTarget[0] == 90 && servoTarget[1] == 90);
  fakeEchoPulse = 1166; advance(500);
  assert(servoTarget[0] == 135 && servoTarget[1] == 45);
  fakeEchoPulse = 0; advance(100);
  assert(servoTarget[0] == 135 && servoTarget[1] == 45);
  advance(650); assert(servoTarget[0] == 90 && servoTarget[1] == 90);
  fakeEchoPulse = 1166; advance(500);
  assert(servoTarget[0] == 135 && servoTarget[1] == 45);
  send("DIST OFF"); advance(50);
  assert(servoTarget[0] == 90 && servoTarget[1] == 90);
  send("STOP"); outputsOff(); send("DIST ON"); fakeEchoPulse = 0;

  // Les poses recolorent seulement les dix cellules IA. Leurs trames
  // et son timeout ne doivent ni couper les six roles locaux ni rearmer les
  // moteurs / son que l'utilisateur vient de couper par USB.
  send("INTERACTIF"); send("SERVO OFF"); send("SON OFF");
  pots[0] = 2048; pots[1] = 2048; pots[2] = 1234;
  ldrRaw = 2000; distanceCm = 40;
  render(fakeNow);
  const uint8_t localCells[] = {2, 4, 6, 9, 11, 15};
  uint32_t localColors[6];
  for (unsigned i = 0; i < 6; ++i) {
    localColors[i] = leds.getPixelColor(Logic::firstPixel(localCells[i]));
    assert(localColors[i] != 0);
  }
  const auto localsUnchanged = [&]() {
    for (unsigned i = 0; i < 6; ++i)
      assert(leds.getPixelColor(Logic::firstPixel(localCells[i])) == localColors[i]);
    outputsOff();
  };
  const auto aiSolid = [&](uint32_t color) {
    for (uint8_t cell = 1; cell <= Config::CORAL_COUNT; ++cell) if (Logic::aiCoral(cell))
      for (unsigned offset = 0; offset < 3; ++offset)
        assert(leds.getPixelColor(Logic::firstPixel(cell) + offset) == color);
  };
  const auto aiAnimated = [&]() {
    const uint32_t first = leds.getPixelColor(Logic::firstPixel(1));
    bool varied = false;
    for (uint8_t cell = 1; cell <= Config::CORAL_COUNT; ++cell) if (Logic::aiCoral(cell)) {
      const uint32_t color = leds.getPixelColor(Logic::firstPixel(cell));
      assert(color != 0);
      varied |= color != first;
    }
    assert(varied);
    localsUnchanged();
  };
  acceptGesture("G,PALM,900", "UART S3"); render(fakeNow);
  aiSolid(0x0000FF); localsUnchanged();
  acceptGesture("G,FIST,600", "UART S3"); render(fakeNow);
  aiSolid(0xFF0000); localsUnchanged();
  fakeNow += 200; acceptGesture("G,FIST,900", "UART S3"); render(fakeNow);
  aiSolid(0x500000); localsUnchanged();
  fakeNow += 300; acceptGesture("G,FIST,900", "UART S3"); render(fakeNow);
  aiSolid(0xFF0000); localsUnchanged();
  // Une ancienne trame vitesse n'est jamais interpretee comme une pose.
  acceptGesture("G,FAST,900", "UART S3"); render(fakeNow);
  aiSolid(0xFF0000); localsUnchanged();
  fakeNow += Config::IA_TIMEOUT_MS + 1; render(fakeNow); aiAnimated();
  uint32_t expiredColors[48];
  for (unsigned pixel = 0; pixel < 48; ++pixel) expiredColors[pixel] = leds.getPixelColor(pixel);
  acceptGesture("G,NONE,0", "UART S3"); render(fakeNow);
  aiAnimated();
  for (unsigned pixel = 0; pixel < 48; ++pixel)
    assert(leds.getPixelColor(pixel) == expiredColors[pixel]);
  acceptGesture("G,PALM,599", "UART S3"); render(fakeNow); aiAnimated();
  for (unsigned pixel = 0; pixel < 48; ++pixel)
    assert(leds.getPixelColor(pixel) == expiredColors[pixel]);
  fakeNow += 1000; render(fakeNow); aiAnimated();
  bool animatedOverTime = false;
  for (unsigned pixel = 0; pixel < 48; ++pixel)
    animatedOverTime |= leds.getPixelColor(pixel) != expiredColors[pixel];
  assert(animatedOverTime);
  send("STOP"); outputsOff();
  puts("PASS proximite2etats40/60, bandehysteresis, perteecho500ms, DISTOFFcentre, accentFISTrepete nonrelance; vrai sketch simule : bootREPOS, BOOT3modes/long, arretsUSB persistants, TESTpixel0..47/invalid48, DEMO48, dixIA paumeBLEU/poingROUGE/aucunemainMULTICOLOREanime, ancienprotocolevitesse rejete, seuil600/timeout sans toucher sixroles locaux ou rearmer sorties");
}
