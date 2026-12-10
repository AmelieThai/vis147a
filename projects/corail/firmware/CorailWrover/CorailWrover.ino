/* Controleur autonome - Freenove ESP32-WROVER-E v3.0.
   Camera debranchee et microSD retiree. Voir README.md avant televersement.
   Ce sketch ne contient PAS de reconnaissance IA. Il recoit les resultats
   d'un programme S3, ou des commandes USB explicitement simulees.
*/
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_NeoPixel.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_SH110X.h>
#include <esp_system.h>
#include <math.h>
#include <new>
#include "config.h"
#include "logic.h"

enum class Mode : uint8_t { TEST, DEMO, INTERACTIF, REPOS };
const char *modeNames[] = {"TEST", "DEMO LED", "INTERACTIF", "REPOS"};
Mode mode = Mode::REPOS;
Adafruit_NeoPixel leds(Config::PIXEL_COUNT, Config::LED_PIN, NEO_GRB + NEO_KHZ800);
// Le controleur est choisi explicitement ; l'adresse I2C ne l'identifie pas.
// Candidat longs Dupont : 100 kHz pendant ET apres chaque transfert OLED.
constexpr uint32_t OLED_I2C_HZ = 100000UL;
enum class OledDriver : uint8_t { SSD1306, SH1106 };
OledDriver oledDriver = OledDriver::SSD1306;
Adafruit_SSD1306 oledSsd1306(128, 64, &Wire, -1, OLED_I2C_HZ, OLED_I2C_HZ);
Adafruit_SH1106G *oledSh1106 = nullptr;
Adafruit_GFX *oled = &oledSsd1306;
uint8_t oledAddress = 0;
HardwareSerial visionPort(1);
Logic::GestureState ai;
Logic::GestureAccent gestureAccent;
Logic::ProximityLatch proximityState;
const char *aiSource = "aucune";
bool potsEnabled = false, ldrEnabled = false, distanceEnabled = false;
bool oledEnabled = false, buttonEnabled = false, uartEnabled = false;
Logic::BootButton modeButton;
bool servoAttached[2] = {false, false};
bool proximityMotion = false, soundEnabled = false, piezoAttached = false;
Logic::ServoCentering servoCentering;
uint16_t lastTone = 0;
float servoPosition[2] = {90, 90};
uint8_t servoTarget[2] = {90, 90};
uint16_t pots[3] = {0, 0, 0}, ldrRaw = 0;
float distanceCm = -1;
uint8_t randomNumber = 0;
uint32_t lastSensors = 0, lastDistance = 0, lastFrame = 0;
uint32_t lastDisplay = 0, lastRandom = 0, lastServo = 0;
bool ledsTestPattern = false;
// Vue ADC facultative par commande USB; affichage normal au demarrage.
bool oledPotsView = false;

struct LineBuffer { char text[80]; uint8_t size = 0; bool discard = false; };
LineBuffer usbLine, visionLine;

void stopServos() {
  for (uint8_t i = 0; i < 2; ++i) {
    if (servoAttached[i]) ledcDetach(Config::SERVO_PINS[i]);
    servoAttached[i] = false;
    pinMode(Config::SERVO_PINS[i], OUTPUT);
    digitalWrite(Config::SERVO_PINS[i], LOW);
  }
  proximityMotion = false;
  servoCentering.cancel();
  proximityState.reset();
}

void stopSound() {
  if (piezoAttached) {
    ledcWriteTone(Config::PIEZO_PIN, 0);
    ledcDetach(Config::PIEZO_PIN);
  }
  pinMode(Config::PIEZO_PIN, OUTPUT);
  digitalWrite(Config::PIEZO_PIN, LOW);
  piezoAttached = soundEnabled = false;
  lastTone = 0;
}

void setMode(Mode next) {
  mode = next;
  gestureAccent.reset();
  ledsTestPattern = false;
  if (next == Mode::INTERACTIF) {
    // Armer uniquement a l'entree explicite du mode, jamais dans loop().
    // SERVO OFF / SON OFF restent donc effectifs jusqu'a une nouvelle entree.
    enableProximityServos();
    enableSound();
  } else {
    stopServos();
    stopSound();
  }
  if (next == Mode::REPOS) {
    ai.clear();
  }
  // Envoyer le noir une fois par entree, pas dans le rendu periodique REPOS.
  if (next == Mode::REPOS || next == Mode::TEST) { leds.clear(); leds.show(); }
  Serial.printf("MODE %s\n", modeNames[uint8_t(mode)]);
}

uint32_t servoDuty(uint8_t angle) {
  const uint32_t microseconds = Config::SERVO_US_MIN +
    uint32_t(angle) * (Config::SERVO_US_MAX - Config::SERVO_US_MIN) / 180U;
  return (microseconds * ((1UL << Config::SERVO_RESOLUTION) - 1UL) + 10000UL) / 20000UL;
}

bool enableServo(uint8_t which) {
  if (servoAttached[which]) return true;
  if (!ledcAttachChannel(Config::SERVO_PINS[which], 50,
                         Config::SERVO_RESOLUTION, Config::SERVO_CHANNELS[which])) {
    Serial.println("ERREUR PWM SERVO");
    return false;
  }
  servoAttached[which] = true;
  servoPosition[which] = servoTarget[which] = Config::SERVO_CENTER;
  ledcWrite(Config::SERVO_PINS[which], servoDuty(Config::SERVO_CENTER));
  return true;
}

void enableProximityServos() {
  proximityState.reset();
  const bool first = enableServo(0), second = enableServo(1);
  servoTarget[0] = servoTarget[1] = Config::SERVO_CENTER;
  // Les canaux deja attaches gardent leur rampe vers le centre.
  proximityMotion = first && second;
  if (proximityMotion) servoCentering.start(); else servoCentering.cancel();
}

void enableSound() {
  if (!piezoAttached) piezoAttached = ledcAttachChannel(
      Config::PIEZO_PIN, 800, 10, Config::PIEZO_CHANNEL);
  soundEnabled = piezoAttached;
  Serial.println(soundEnabled ? "SON ACTIVE (piezo passif)" : "ERREUR PWM PIEZO");
}

void enablePots() {
  for (uint8_t pin : Config::POT_PINS) pinMode(pin, INPUT);
  potsEnabled = true;
}
void enableLdr() { pinMode(Config::LDR_PIN, INPUT); ldrEnabled = true; }
void enableDistance() {
  pinMode(Config::TRIG_PIN, OUTPUT);
  digitalWrite(Config::TRIG_PIN, LOW);
  pinMode(Config::ECHO_PIN, INPUT);
  distanceEnabled = true;
}
void enableUart() {
  if (!uartEnabled) {
    visionPort.setRxBufferSize(256);
    visionPort.begin(Config::UART_BAUD, SERIAL_8N1, Config::UART_RX, Config::UART_TX);
    uartEnabled = true;
    visionPort.println("CORAIL_READY");
  }
  Serial.println("UART1 ACTIVE RX19 TX23 115200 (pas de modele IA dans ce sketch)");
}

const char *oledDriverName() {
  return oledDriver == OledDriver::SH1106 ? "SH1106" : "SSD1306";
}

void clearOled() {
  if (oledDriver == OledDriver::SH1106) oledSh1106->clearDisplay();
  else oledSsd1306.clearDisplay();
}

void pushOled() {
  if (oledDriver == OledDriver::SH1106) oledSh1106->display();
  else oledSsd1306.display();
}

void disableOled() {
  if (oledEnabled) { clearOled(); pushOled(); }
  oledEnabled = false;
}

void enableOled() {
  if (oledEnabled) return;
  Wire.begin(Config::SDA_PIN, Config::SCL_PIN);
  Wire.setClock(OLED_I2C_HZ); // scan egalement a 100 kHz
  Wire.setTimeOut(20);
  oledAddress = 0;
  const uint8_t candidates[] = {0x3C, 0x3D};
  // Ce scan ne trouve qu'une adresse, jamais le modele du controleur.
  for (uint8_t candidate : candidates) {
    Wire.beginTransmission(candidate);
    if (Wire.endTransmission() == 0) { oledAddress = candidate; break; }
  }
  if (!oledAddress) { Serial.println("OLED ABSENT a 0x3C / 0x3D ; programme continue"); return; }
  if (oledDriver == OledDriver::SH1106) {
    // Reconstruire via le destructeur public libere le peripherique I2C
    // alloue par GFX 1.12.6 a chaque begin(), y compris apres OLED OFF/ON.
    delete oledSh1106;
    oledSh1106 = new (std::nothrow) Adafruit_SH1106G(128, 64, &Wire, -1, OLED_I2C_HZ, OLED_I2C_HZ);
    oled = oledSh1106;
    oledEnabled = oledSh1106 && oledSh1106->begin(oledAddress, false);
  } else {
    oled = &oledSsd1306;
    oledEnabled = oledSsd1306.begin(SSD1306_SWITCHCAPVCC, oledAddress, false, false);
  }
  if (oledEnabled) {
    clearOled();
    oled->setFont(nullptr); oled->setTextWrap(false);
    oled->setTextColor(1); oled->setTextSize(2);
    oled->setCursor(0, 0); oled->print(modeNames[uint8_t(mode)]);
    pushOled();
    lastDisplay = millis() - 300; // toutes les donnees des la prochaine boucle
  }
  Serial.printf("OLED %s adresse 0x%02X pilote choisi=%s (non auto-identifie)\n",
                oledEnabled ? "ACTIF" : "ERREUR", oledAddress, oledDriverName());
}

void selectOledDriver(OledDriver next) {
  disableOled();
  oledDriver = next;
  enableOled();
}

void enableButton() {
  pinMode(Config::MODE_BUTTON_PIN, INPUT_PULLUP);
  modeButton.reset(millis(), digitalRead(Config::MODE_BUTTON_PIN) == LOW);
  buttonEnabled = true;
  Serial.println("BOUTON BOOT/IO0 ACTIF : court=mode, long=REPOS ; relacher avant usage");
}

void status() {
  const auto gesture = ai.effective(millis(), Config::IA_TIMEOUT_MS, Config::IA_MIN_CONFIDENCE);
  Serial.printf("MODE=%s LED=%u luminosite=%u/255 IA=%s score=%u source=%s\n",
                modeNames[uint8_t(mode)], Config::PIXEL_COUNT, Config::BRIGHTNESS,
                Logic::gestureName(gesture), ai.frame.confidence, aiSource);
  Serial.printf("BLOCS=%u LED_PAR_BLOC=%u ORDRE=", Config::LED_CORAL_COUNT, Config::PIXELS_PER_CORAL);
  for (uint8_t block = 0; block < Config::LED_CORAL_COUNT; ++block)
    Serial.printf("%sC%02u", block ? "," : "", Config::LED_CORALS[block]);
  Serial.print(" ; SANS_LED=");
  bool missingLed = false;
  for (uint8_t cell = 1; cell <= Config::CORAL_COUNT; ++cell) if (!Logic::hasLed(cell)) {
    Serial.printf("%sC%02u", missingLed ? "," : "", cell);
    missingLed = true;
  }
  if (!missingLed) Serial.print("aucun");
  Serial.println();
  Serial.printf("POTS=%d LDR=%d DIST=%d OLED=%d BOUTON_IO0=%d UART=%d SERVO1=%d SERVO2=%d SON=%d\n",
                potsEnabled, ldrEnabled, distanceEnabled, oledEnabled, buttonEnabled,
                uartEnabled, servoAttached[0], servoAttached[1], soundEnabled);
  Serial.printf("PROX_AUTO=%d CENTRAGE=%d CIBLES=%u,%u POSITIONS=%.1f,%.1f EXCURSION=%u\n",
                proximityMotion,
                proximityMotion && servoCentering.active(),
                servoTarget[0], servoTarget[1], servoPosition[0], servoPosition[1], Config::SERVO_EXCURSION);
}

void help() {
  Serial.println("HELP STATUS STOP REPOS DEMO INTERACTIF TEST");
  Serial.printf("LEDS | PIXEL=index0..%u,R,G,B | LEDS OFF ; %u blocs de%u LED\n",
                Config::PIXEL_COUNT - 1, Config::LED_CORAL_COUNT, Config::PIXELS_PER_CORAL);
  Serial.println("POTS [OFF] | LDR [OFF] | DIST [OFF] | OLED [OFF] | BOUTON [OFF] | UART [OFF]");
  Serial.println("OLED SSD1306 | OLED SH1106 : choisir le pilote ; OLED/ON garde ce choix");
  Serial.println("OLED POTS : valeurs ADC 34/35/VP ; OLED NORMAL : affichage habituel");
  Serial.println("SERVO1=45..135 | SERVO2=45..135 | SERVO ON | SERVO OFF | SON ON | SON OFF");
  Serial.println("SERVO ON : centre1s puis PROCHE<40cm135/45; LOIN>60cm90/90; graceecho500ms; rampe6deg/20ms ; angle physique non calibre");
  Serial.println("IA=PALM,900 | IA=FIST,900 | IA=NONE,0 (SIMULATION USB)");
  Serial.println("UART: G,PALM|FIST|NONE,score0..1000 puis nouvelle ligne ; timeout2s");
  Serial.println("S3 : modele de vision distingue paume ouverte / poing ferme ; aucune mesure de vitesse.");
  Serial.println("PALM=bleu ; FIST=rouge ; accent colore500ms puis fixe; NONE=arc-en-ciel rapide des10coraux IA.");
  Serial.println("Les anciennes trames FAST/SLOW/FIVE/TWO/LIKE sont rejetees.");
  Serial.println("BOOT/IO0 : court REPOS->DEMO->INTERACTIF->REPOS ; depuisTEST->DEMO ; long1,2s=REPOS");
  Serial.println("INTERACTIF arme moteurs/son ; TEST, DEMO et REPOS les coupent. Potentiometre son au minimum=muet.");
  Serial.println("Appuyer apres demarrage, pas pendant RESET. Demarrage REPOS, entrees/OLED/UART prets.");
}

void acceptGesture(const char *line, const char *source) {
  Logic::GestureFrame frame;
  if (!Logic::parseGesture(line, frame)) { Serial.println("TRAME IA REJETEE"); return; }
  ai.accept(frame, millis());
  aiSource = source;
}

bool pixelCommand(char *arguments) {
  unsigned values[4];
  char *at = arguments;
  for (uint8_t i = 0; i < 4; ++i) {
    char *separator = strchr(at, ',');
    if ((i < 3 && !separator) || (i == 3 && separator)) return false;
    if (separator) *separator = '\0';
    if (!Logic::integer(at, 0, i == 0 ? Config::PIXEL_COUNT - 1 : 255, values[i])) return false;
    at = separator ? separator + 1 : nullptr;
  }
  setMode(Mode::TEST); ledsTestPattern = false;
  leds.clear(); leds.setPixelColor(values[0], values[1], values[2], values[3]); leds.show();
  Serial.printf("PIXEL %u (limite luminosite appliquee)\n", values[0]);
  return true;
}

void command(char *text) {
  // Les commandes ASCII sont insensibles a la casse, sans espaces superflus.
  for (char *p = text; *p; ++p) if (*p >= 'a' && *p <= 'z') *p -= ('a' - 'A');
  if (!strcmp(text, "HELP")) { help(); return; }
  if (!strcmp(text, "STATUS")) { status(); return; }
  if (!strcmp(text, "STOP") || !strcmp(text, "REPOS")) { setMode(Mode::REPOS); return; }
  if (!strcmp(text, "DEMO")) { setMode(Mode::DEMO); return; }
  if (!strcmp(text, "INTERACTIF")) { setMode(Mode::INTERACTIF); return; }
  if (!strcmp(text, "TEST")) { setMode(Mode::TEST); return; }
  if (!strcmp(text, "LEDS")) { setMode(Mode::TEST); ledsTestPattern = true; return; }
  if (!strcmp(text, "LEDS OFF")) { ledsTestPattern = false; leds.clear(); leds.show(); setMode(Mode::TEST); return; }
  if (!strncmp(text, "PIXEL=", 6)) {
    if (!pixelCommand(text + 6)) Serial.println("ERREUR PIXEL=index,R,G,B");
    return;
  }
  if (!strcmp(text, "SERVO OFF")) { stopServos(); Serial.println("SERVOS DETACHES"); return; }
  if (!strcmp(text, "SERVO ON")) {
    enableProximityServos();
    Serial.println("SERVO ON demande explicitement : centre90 maintenu1s, puis proximite si INTERACTIF et DIST actif");
    return;
  }
  if (!strncmp(text, "SERVO1=", 7) || !strncmp(text, "SERVO2=", 7)) {
    unsigned angle;
    if (!Logic::integer(text + 7, Config::SERVO_MIN, Config::SERVO_MAX, angle)) {
      Serial.println("ERREUR angle autorise45..135"); return;
    }
    const uint8_t which = text[5] == '1' ? 0 : 1;
    proximityMotion = false;
    servoCentering.cancel();
    if (enableServo(which)) servoTarget[which] = uint8_t(angle);
    Serial.printf("SERVO%u cible=%u (test explicite)\n", which + 1, angle);
    return;
  }
  if (!strcmp(text, "SON ON") || !strcmp(text, "SOUND ON")) { enableSound(); return; }
  if (!strcmp(text, "SON OFF") || !strcmp(text, "SOUND OFF")) { stopSound(); return; }
  if (!strncmp(text, "IA=", 3)) {
    char line[48]; snprintf(line, sizeof(line), "G,%s", text + 3);
    Logic::GestureFrame parsed;
    if (!Logic::parseGesture(line, parsed)) { Serial.println("ERREUR IA=PALM,900 / FIST,900 / NONE,0"); return; }
    setMode(Mode::INTERACTIF);
    acceptGesture(line, "USB SIMULEE");
    Serial.println("IA SIMULEE PAR USB, pas d'inference S3 ; expire dans2s");
    return;
  }
  if (!strcmp(text, "POTS") || !strcmp(text, "POTS ON")) { enablePots(); Serial.println("POTS ACTIFS ADC1 34/35/36 (0..4095)"); return; }
  if (!strcmp(text, "POTS OFF")) { potsEnabled = false; return; }
  if (!strcmp(text, "LDR") || !strcmp(text, "LDR ON")) { enableLdr(); Serial.println("LDR ACTIVE ADC1 GPIO39"); return; }
  if (!strcmp(text, "LDR OFF")) { ldrEnabled = false; return; }
  if (!strcmp(text, "DIST") || !strcmp(text, "DIST ON")) { enableDistance(); Serial.println("HC-SR04 ACTIF, ECHO doit avoir son diviseur"); return; }
  if (!strcmp(text, "DIST OFF")) { distanceEnabled = false; distanceCm = -1; proximityState.reset(); return; }
  if (!strcmp(text, "OLED POTS")) { oledPotsView = true; enablePots(); enableOled(); Serial.println("OLED VUE POTS ADC 34/35/VP 0..4095"); return; }
  if (!strcmp(text, "OLED NORMAL")) { oledPotsView = false; enableOled(); Serial.println("OLED VUE NORMALE"); return; }
  if (!strcmp(text, "OLED") || !strcmp(text, "OLED ON")) { enableOled(); return; }
  if (!strcmp(text, "OLED SSD1306")) { selectOledDriver(OledDriver::SSD1306); return; }
  if (!strcmp(text, "OLED SH1106")) { selectOledDriver(OledDriver::SH1106); return; }
  if (!strcmp(text, "OLED OFF")) { disableOled(); return; }
  if (!strcmp(text, "BOUTON") || !strcmp(text, "BOUTON ON")) { enableButton(); return; }
  if (!strcmp(text, "BOUTON OFF")) { buttonEnabled = false; return; }
  if (!strcmp(text, "UART") || !strcmp(text, "UART ON")) { enableUart(); return; }
  if (!strcmp(text, "UART OFF")) { if (uartEnabled) visionPort.end(); uartEnabled = false; ai.clear(); return; }
  Serial.println("COMMANDE INCONNUE ; HELP");
}

void pump(Stream &source, LineBuffer &buffer, bool isVision) {
  uint8_t budget = 96;
  while (budget-- && source.available()) {
    const char c = char(source.read());
    if (c == '\r') continue;
    if (c == '\n') {
      if (!buffer.discard && buffer.size) {
        buffer.text[buffer.size] = '\0';
        if (isVision) acceptGesture(buffer.text, "UART S3"); else command(buffer.text);
      } else if (buffer.discard) Serial.println("LIGNE TROP LONGUE REJETEE");
      buffer.size = 0; buffer.discard = false;
    } else if (!buffer.discard) {
      if (c < 32 || c > 126 || buffer.size >= sizeof(buffer.text) - 1) buffer.discard = true;
      else buffer.text[buffer.size++] = c;
    }
  }
}

void sensors(uint32_t now) {
  if (uint32_t(now - lastSensors) >= 50) {
    lastSensors = now;
    if (potsEnabled) for (uint8_t i = 0; i < 3; ++i) pots[i] = analogRead(Config::POT_PINS[i]);
    if (ldrEnabled) ldrRaw = analogRead(Config::LDR_PIN);
  }
  if (distanceEnabled && uint32_t(now - lastDistance) >= Config::DISTANCE_PERIOD_MS) {
    lastDistance = now;
    digitalWrite(Config::TRIG_PIN, LOW); delayMicroseconds(2);
    digitalWrite(Config::TRIG_PIN, HIGH); delayMicroseconds(10);
    digitalWrite(Config::TRIG_PIN, LOW);
    const uint32_t pulse = pulseIn(Config::ECHO_PIN, HIGH, 12000UL);
    distanceCm = pulse ? pulse * 0.0343f / 2.0f : -1;
    proximityState.sample(distanceCm, now, Config::SERVO_NEAR_CM, Config::SERVO_FAR_CM);
  }
  if (ldrEnabled && uint32_t(now - lastRandom) >= 1000) {
    lastRandom = now;
    randomNumber = uint8_t(random(1, Logic::ldrMaximum(ldrRaw) + 1));
  }
}

void pollModeButton(uint32_t now) {
  if (!buttonEnabled) return;
  const auto event = modeButton.update(digitalRead(Config::MODE_BUTTON_PIN) == LOW,
                                      now, Config::BUTTON_DEBOUNCE_MS,
                                      Config::BUTTON_LONG_MS);
  if (event == Logic::ButtonEvent::SHORT_PRESS) {
    setMode(Mode(Logic::nextModeIndex(uint8_t(mode))));
  } else if (event == Logic::ButtonEvent::LONG_PRESS) {
    setMode(Mode::REPOS);
  }
}

void actuators(uint32_t now) {
  if (mode == Mode::INTERACTIF && proximityMotion) {
    const bool bothAtCenter = servoPosition[0] == Config::SERVO_CENTER &&
                              servoPosition[1] == Config::SERVO_CENTER;
    const bool centering = servoCentering.update(now, bothAtCenter, Config::SERVO_CENTER_HOLD_MS);
    const bool near = distanceEnabled && !centering &&
                      proximityState.active(now, Config::DISTANCE_LOST_GRACE_MS);
    const auto targets = Logic::proximityTargets(near, Config::SERVO_CENTER,
                                                 Config::SERVO_EXCURSION);
    servoTarget[0] = targets.first;
    servoTarget[1] = targets.second;
  }
  if (uint32_t(now - lastServo) >= Config::SERVO_UPDATE_MS) {
    lastServo = now;
    for (uint8_t i = 0; i < 2; ++i) if (servoAttached[i]) {
      float difference = float(servoTarget[i]) - servoPosition[i];
      servoPosition[i] += constrain(difference, -Config::SERVO_STEP_DEGREES, Config::SERVO_STEP_DEGREES);
      ledcWrite(Config::SERVO_PINS[i], servoDuty(uint8_t(lroundf(servoPosition[i]))));
    }
  }
  const uint16_t tone = soundEnabled && mode == Mode::INTERACTIF && potsEnabled
    ? Logic::piezoFrequency(pots[1], Config::PIEZO_DEADZONE_ADC) : 0;
  if (piezoAttached && tone != lastTone) { ledcWriteTone(Config::PIEZO_PIN, tone); lastTone = tone; }
}

void coral(uint8_t number, uint8_t r, uint8_t g, uint8_t b) {
  const uint16_t first = Logic::firstPixel(number);
  if (first == Config::NO_PIXEL) return;
  for (uint8_t i = 0; i < Config::PIXELS_PER_CORAL; ++i)
    leds.setPixelColor(first + i, r, g, b);
}

void render(uint32_t now) {
  if (mode == Mode::REPOS) return; // noir deja transmis a l'entree du mode
  if (mode == Mode::TEST && !ledsTestPattern) return; // conserve le pixel de test
  leds.clear();
  const float seconds = now * .001f;
  if (mode == Mode::DEMO || mode == Mode::TEST) {
    for (uint8_t cell : Config::LED_CORALS) {
      const uint16_t hue = uint16_t(now * 8 + cell * 3000);
      const uint8_t level = uint8_t(80 + 70 * (1 + sinf(seconds * 1.1f - cell * .5f)));
      const uint32_t color = leds.ColorHSV(hue, 200, level);
      coral(cell, uint8_t(color >> 16), uint8_t(color >> 8), uint8_t(color));
    }
  } else {
    const auto gesture = ai.effective(now, Config::IA_TIMEOUT_MS, Config::IA_MIN_CONFIDENCE);
    const uint8_t accent = gestureAccent.level(gesture, now);
    uint8_t rank = 0;
    for (uint8_t cell : Config::LED_CORALS) if (Logic::aiCoral(cell)) {
      switch (gesture) {
        case Logic::Gesture::PALM: coral(cell, 0, 0, accent); break;
        case Logic::Gesture::FIST: coral(cell, accent, 0, 0); break;
        default: {
          const uint16_t hue = uint16_t(now * 24UL + uint32_t(rank) * 65535UL / 10UL);
          const uint8_t value = uint8_t(210 + 45 * sinf(seconds * 3.0f - rank * .65f));
          const uint32_t color = leds.ColorHSV(hue, 255, value);
          coral(cell, uint8_t(color >> 16), uint8_t(color >> 8), uint8_t(color));
          break;
        }
      }
      ++rank;
    }
    // Le timeout IA ne touche pas ces six cellules ni les capteurs / moteurs.
    if (potsEnabled) {
      const uint8_t level = Logic::intensityLevel(pots[0], Config::INTENSITY_DEADZONE_ADC);
      coral(4, level, uint8_t(uint16_t(level) * 40 / 255), 0);
      const uint32_t color = leds.ColorHSV(uint16_t(uint32_t(pots[2]) * 65535 / 4095), 255, 255);
      coral(15, uint8_t(color >> 16), uint8_t(color >> 8), uint8_t(color));
      coral(2, 5, 35, 60); coral(9, 20, 12, 35);
    }
    if (ldrEnabled) {
      const uint8_t band = Logic::lightBand(ldrRaw);
      if (band == 0) coral(6, 0, 0, 180);
      else if (band == 1) coral(6, 255, 70, 0);
      else coral(6, 210, 210, 210);
    }
    if (distanceEnabled) {
      if (proximityState.active(now, Config::DISTANCE_LOST_GRACE_MS)) coral(11, 255, 0, 60);
      else coral(11, 0, 180, 60);
    }
  }
  leds.show();
}

void display(uint32_t now) {
  if (!oledEnabled || uint32_t(now - lastDisplay) < 300) return;
  lastDisplay = now;
  clearOled();
  if (oledPotsView) {
    oled->setTextSize(2); oled->setCursor(0, 0); oled->print("POTS ADC");
    const char *labels[] = {"34:", "35:", "VP:"};
    for (uint8_t i = 0; i < 3; ++i) {
      oled->setCursor(0, 16 * (i + 1)); oled->print(labels[i]);
      if (potsEnabled) oled->print(pots[i]); else oled->print("OFF");
    }
    pushOled();
    return;
  }
  // Quatre lignes de16px : INTERACTIF et IA:OUVERTE tiennent sur120px.
  oled->setTextSize(2); oled->setCursor(0, 0);
  oled->print(modeNames[uint8_t(mode)]);
  oled->setCursor(0, 16); oled->print("D:");
  if (!distanceEnabled) oled->print("OFF");
  else if (distanceCm > 0) { oled->print(distanceCm, 0); oled->print("cm"); }
  else oled->print("--");
  oled->setCursor(0, 32); oled->print("IA:");
  oled->print(Logic::gestureDisplayName(ai.effective(now, Config::IA_TIMEOUT_MS, Config::IA_MIN_CONFIDENCE)));
  oled->setCursor(0, 48); oled->print("N:");
  if (ldrEnabled) oled->print(randomNumber); else oled->print("--");
  pushOled();
}

void setup() {
  Serial.begin(Config::USB_BAUD);
  leds.begin(); leds.setBrightness(Config::BRIGHTNESS); leds.clear(); leds.show();
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);
  randomSeed(esp_random());
  stopServos(); stopSound();
  if (Config::START_POTS) enablePots();
  if (Config::START_LDR) enableLdr();
  if (Config::START_DISTANCE) enableDistance();
  if (Config::START_OLED) enableOled();
  if (Config::START_BUTTON) enableButton();
  if (Config::START_UART) enableUart();
  Serial.println("CORAIL_WROVER_READY autonome_16sections48_paume_poing_etats_marques_max255 ; camera/SD non initialisees");
  help();
}

void loop() {
  pump(Serial, usbLine, false);
  if (uartEnabled) pump(visionPort, visionLine, true);
  // acceptGesture() horodate les nouvelles trames pendant pump(). Relever le
  // temps ensuite evite un age unsigned negatif pendant leur premiere frame.
  const uint32_t now = millis();
  sensors(now); pollModeButton(now); actuators(now); display(now);
  if (uint32_t(now - lastFrame) >= Config::FRAME_MS) { lastFrame = now; render(now); }
  static uint32_t lastReport = 0;
  if ((potsEnabled || ldrEnabled || distanceEnabled) && uint32_t(now - lastReport) >= 1000) {
    lastReport = now;
    Serial.printf("CAPTEURS pots=%u,%u,%u LDR=%u distance=%.1fcm\n", pots[0], pots[1], pots[2], ldrRaw, distanceCm);
  }
  delay(1);
}
