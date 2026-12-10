/*
  VIS147A - suivi de lumiere : deux 28BYJ-48/ULN2003 et HC-SR04 obligatoire.
  Aucun mouvement au demarrage. F1011\n engage le suivi ; K le maintient.
  S reste prioritaire, y compris au milieu d'une trame F ou d'un lot serie.
  Aucun pulseIn(), Stepper.step() ou deplacement automatique au reset.
*/
#include <Arduino.h>
#include <avr/pgmspace.h>
#include <stdio.h>

const uint8_t MOTOR_PINS[2][4] = {{11, 12, 13, 4}, {A2, A3, A4, A5}};
const uint8_t TRIG_PIN = 2;
const uint8_t ECHO_PIN = 3;
const uint8_t HALF_STEPS[8][4] = {
  {1, 0, 0, 0}, {1, 1, 0, 0}, {0, 1, 0, 0}, {0, 1, 1, 0},
  {0, 0, 1, 0}, {0, 0, 1, 1}, {0, 0, 0, 1}, {1, 0, 0, 1}
};
const uint16_t MANUAL_STEPS = 256;
const uint16_t MANUAL_STEP_MS = 3;
const uint16_t MANUAL_LIMIT_MS = 1000;
const uint16_t CALIBRATION_MS = 2000;
const uint16_t KEEPALIVE_MS = 2000;
const uint32_t FOLLOW_LIMIT_MS = 90000UL;
const uint16_t FRAME_TIMEOUT_MS = 500;
const uint16_t STATUS_MS = 250;
const uint8_t LIGHT_SAMPLE_MS = 10;
const uint8_t SONAR_PERIOD_MS = 70;
const uint32_t SONAR_TIMEOUT_US = 25000UL;
const uint16_t SONAR_STALE_MS = 300;
const uint16_t OBSTACLE_CM = 20;
const uint16_t CLEAR_CM = 25;
const uint16_t LIGHT_ON = 80;
const uint16_t LIGHT_OFF = 45;
const int16_t TURN_ON = 70;
const int16_t TURN_OFF = 35;
const uint8_t START_STEP_MS = 12;
const uint8_t CRUISE_STEP_MS = 5;  // Toujours >= 3 ms par demi-pas.
const uint8_t ACCELERATION_MS = 80;

enum Activity : uint8_t { NONE, MANUAL, FOLLOW };
enum Mode : uint8_t {
  STOP, CALIBRATION, ATTENTE_LUMIERE, AVANCE, GAUCHE, DROITE, OBSTACLE, CAPTEUR
};
enum FrameState : uint8_t { COMMANDS, FOLLOW_FRAME, DISCARD_FRAME };
Activity activity = NONE;
Mode currentMode = STOP;
FrameState frameState = COMMANDS;

struct WheelState {
  bool running;
  bool energized;
  uint8_t phase;
  uint8_t intervalMs;
  uint32_t phaseAt;
  uint32_t accelerationAt;
};
WheelState wheels[2] = {{false, false, 7, START_STEP_MS, 0, 0},
                        {false, false, 7, START_STEP_MS, 0, 0}};
uint8_t manualMotor = 0;
int8_t manualDirection = 1;
uint16_t manualSteps = 0;
uint32_t manualStartedAt = 0;
uint32_t manualPhaseAt = 0;

bool p1IsLeft = true;
bool invertLeft = false;
bool invertRight = true;
bool lightRises = true;
bool calibrating = false;
bool lightPresent = false;
int8_t steering = 0;  // -1 : tourner gauche ; +1 : tourner droite.
uint32_t followStartedAt = 0;
uint32_t keepaliveAt = 0;
uint32_t calibrationSum[2] = {0, 0};
uint16_t calibrationSamples = 0;
uint16_t baseline[2] = {0, 0};
uint16_t lightRaw[2] = {0, 0};
int16_t lightFilteredQ3[2] = {0, 0};
uint32_t lightSampleAt = 0;
uint32_t statusAt = 0;

char followBits[4];
uint8_t followBitCount = 0;
uint32_t frameStartedAt = 0;

// Acquisition ECHO par interruption : aucune attente du front ou de l'echo.
volatile bool echoListening = false;
volatile bool echoRisingSeen = false;
volatile bool echoReady = false;
volatile uint32_t echoRiseUs = 0;
volatile uint32_t echoPulseUs = 0;
volatile uint32_t echoFinishedUs = 0;
bool sonarPending = false;
bool sonarValid = false;
bool clearanceOpen = false;
uint8_t clearanceCount = 0;
int16_t distanceCm = -1;
uint32_t sonarStartedUs = 0;
uint32_t sonarPingAt = 0;
uint32_t sonarResultAt = 0;

// La file TX reserve 48 octets aux ACK d'arret. Ne jamais bloquer les moteurs
// sur Serial.print(), meme quand l'hote ne lit plus ou demande trop de H.
char txBuffer[256];
uint16_t txHead = 0;
uint16_t txTail = 0;
uint16_t txUsed = 0;
const uint8_t TX_STOP_RESERVE = 48;

void enqueueByte(char value) {
  txBuffer[txHead] = value;
  txHead = (txHead + 1) % sizeof(txBuffer);
  ++txUsed;
}

bool queueLine(const __FlashStringHelper *message, bool urgent = false) {
  const char *flash = reinterpret_cast<const char *>(message);
  const size_t length = strlen_P(flash);
  if (length + 2 + (urgent ? 0 : TX_STOP_RESERVE) > sizeof(txBuffer) - txUsed) return false;
  for (size_t i = 0; i < length; ++i) enqueueByte(pgm_read_byte(flash + i));
  enqueueByte('\r');
  enqueueByte('\n');
  return true;
}

bool queueLine(const char *message) {
  const size_t length = strlen(message);
  if (length + 2 + TX_STOP_RESERVE > sizeof(txBuffer) - txUsed) return false;
  for (size_t i = 0; i < length; ++i) enqueueByte(message[i]);
  enqueueByte('\r');
  enqueueByte('\n');
  return true;
}

void serviceSerialOutput() {
  int capacity = Serial.availableForWrite();
  while (capacity-- > 0 && txUsed > 0) {
    Serial.write(static_cast<uint8_t>(txBuffer[txTail]));
    txTail = (txTail + 1) % sizeof(txBuffer);
    --txUsed;
  }
}

void announceProtocol() {
  if (sizeof(txBuffer) - txUsed < 140) return;
  queueLine(F("VIS147A_LIGHT_STEPPER_v1"));
  queueLine(F("1/3=P1+/-256;2/4=P2+/-256;F=FOLLOW;K=KEEP;S=STOP"));
}

void releaseMotor(uint8_t motor) {
  for (uint8_t coil = 0; coil < 4; ++coil) digitalWrite(MOTOR_PINS[motor][coil], LOW);
  wheels[motor].energized = false;
  wheels[motor].running = false;
  wheels[motor].intervalMs = START_STEP_MS;
}

void allOutputsOff() {
  // Les six broches des anciens moteurs DC sont toujours inactives.
  analogWrite(5, 0);
  analogWrite(6, 0);
  for (uint8_t pin = 5; pin <= 10; ++pin) digitalWrite(pin, LOW);
  releaseMotor(0);
  releaseMotor(1);
}

void stopEverything() {
  allOutputsOff();
  activity = NONE;
  currentMode = STOP;
  calibrating = false;
  lightPresent = false;
  steering = 0;
  manualSteps = 0;
}

void finishFollow() {
  stopEverything();
  queueLine(F("SUIVI TERMINE"), true);
}

void emitHalfStep(uint8_t motor, int8_t direction) {
  wheels[motor].phase = (wheels[motor].phase + (direction > 0 ? 1 : 7)) & 7;
  // Retirer d'abord les anciennes phases : jamais trois bobines actives.
  for (uint8_t coil = 0; coil < 4; ++coil) digitalWrite(MOTOR_PINS[motor][coil], LOW);
  for (uint8_t coil = 0; coil < 4; ++coil) {
    digitalWrite(MOTOR_PINS[motor][coil], HALF_STEPS[wheels[motor].phase][coil] ? HIGH : LOW);
  }
  wheels[motor].energized = true;
}

void startManual(uint8_t motor, int8_t direction) {
  const __FlashStringHelper *ack;
  if (motor == 0) ack = direction > 0
    ? F("TEST PAS1 + - 256 demi-pas") : F("TEST PAS1 - - 256 demi-pas");
  else ack = direction > 0
    ? F("TEST PAS2 + - 256 demi-pas") : F("TEST PAS2 - - 256 demi-pas");
  if (!queueLine(ack)) return;
  allOutputsOff();
  activity = MANUAL;
  currentMode = STOP;  // L'essai manuel est annonce par son ACK, pas par un mode suivi.
  manualMotor = motor;
  manualDirection = direction;
  manualStartedAt = static_cast<uint32_t>(millis());
  manualPhaseAt = manualStartedAt;
  manualSteps = 1;
  emitHalfStep(motor, direction);
}

void serviceManual(uint32_t now) {
  if (activity != MANUAL) return;
  if (now - manualStartedAt >= MANUAL_LIMIT_MS ||
      (manualSteps >= MANUAL_STEPS && now - manualPhaseAt >= MANUAL_STEP_MS)) {
    stopEverything();
    queueLine(F("ARRET AUTOMATIQUE"), true);
  } else if (now - manualPhaseAt >= MANUAL_STEP_MS) {
    emitHalfStep(manualMotor, manualDirection);
    ++manualSteps;
    manualPhaseAt = now;  // Aucun rattrapage de pas en rafale.
  }
}

void startFollow(const char *bits, uint32_t now) {
  if (!queueLine(F("SUIVI DEMARRE"))) return;
  allOutputsOff();
  p1IsLeft = bits[0] == '1';
  invertLeft = bits[1] == '1';
  invertRight = bits[2] == '1';
  lightRises = bits[3] == '1';
  activity = FOLLOW;
  currentMode = CALIBRATION;
  calibrating = true;
  followStartedAt = now;
  keepaliveAt = now;
  lightPresent = false;
  steering = 0;
  calibrationSamples = 0;
  calibrationSum[0] = calibrationSum[1] = 0;
  for (uint8_t side = 0; side < 2; ++side) lightFilteredQ3[side] = lightRaw[side] * 8;
}

void resetFrame(FrameState next) {
  frameState = next;
  followBitCount = 0;
}

void serviceSerialInput(uint32_t now) {
  // Un K arrivant trop tard ne peut pas ressusciter un bail deja expire.
  if (activity == FOLLOW &&
      (now - keepaliveAt >= KEEPALIVE_MS || now - followStartedAt >= FOLLOW_LIMIT_MS)) {
    finishFollow();
  }
  if (frameState == FOLLOW_FRAME && now - frameStartedAt >= FRAME_TIMEOUT_MS) {
    resetFrame(DISCARD_FRAME);
    queueLine(F("REFUS F INCOMPLET"));
  }
  char pendingAction = 0;
  char pendingBits[4] = {'0', '0', '0', '0'};
  bool stopSeen = false;
  bool helpSeen = false;
  bool keepSeen = false;
  bool busyRejected = false;
  bool badFrame = false;
  bool badCommand = false;

  // Borne a un tampon RX Uno : un flux entrant continu ne peut bloquer loop().
  for (uint8_t count = 0; count < 64 && Serial.available() > 0; ++count) {
    char command = static_cast<char>(Serial.read());
    if (command >= 'a' && command <= 'z') command -= ('a' - 'A');
    if (command == 'S') {
      // Arret physique immediat, avant meme de finir de lire le lot serie.
      stopEverything();
      stopSeen = true;
      pendingAction = 0;
      keepSeen = false;
      resetFrame(frameState == COMMANDS ? COMMANDS : DISCARD_FRAME);
      continue;
    }
    if (command == 'H') {
      helpSeen = true;
      // H reste disponible meme apres une trame F interrompue ; ses bits
      // restants sont jetes jusqu'au saut de ligne, jamais executes.
      if (frameState != COMMANDS) resetFrame(DISCARD_FRAME);
      continue;
    }
    if (frameState == DISCARD_FRAME) {
      if (command == '\n') resetFrame(COMMANDS);
      continue;
    }
    if (frameState == FOLLOW_FRAME) {
      if (command == '\r') continue;
      if (command == '\n') {
        if (followBitCount == 4) {
          if (!stopSeen && activity == NONE && pendingAction == 0) {
            pendingAction = 'F';
            for (uint8_t i = 0; i < 4; ++i) pendingBits[i] = followBits[i];
          } else if (!stopSeen) busyRejected = true;
        } else badFrame = true;
        resetFrame(COMMANDS);
      } else if ((command == '0' || command == '1') && followBitCount < 4) {
        followBits[followBitCount++] = command;
      } else {
        badFrame = true;
        resetFrame(DISCARD_FRAME);
      }
      continue;  // Les bits F ne deviennent JAMAIS des commandes manuelles.
    }
    if (command == '\r' || command == '\n' || command == ' ' || command == '\t') continue;
    if (command == 'K') keepSeen = true;
    else if (command == 'F') {
      resetFrame(FOLLOW_FRAME);
      frameStartedAt = now;
    } else if (command >= '1' && command <= '4') {
      if (!stopSeen && activity == NONE && pendingAction == 0) pendingAction = command;
      else if (!stopSeen) busyRejected = true;
    } else badCommand = true;  // Dont G/D : les moteurs DC ne sont pas proposes.
  }

  if (stopSeen) queueLine(F("ARRET DEMANDE"), true);
  if (helpSeen) announceProtocol();
  if (stopSeen) return;  // S annule tout mouvement de ce meme lot, avant ou apres lui.
  if (badFrame) queueLine(F("REFUS F INVALIDE"));
  if (badCommand) queueLine(F("REFUS COMMANDE"));
  if (busyRejected) queueLine(F("REFUS OCCUPE"));
  if (keepSeen && activity == FOLLOW) keepaliveAt = now;
  switch (pendingAction) {
    case 'F': startFollow(pendingBits, now); break;
    case '1': startManual(0, 1); break;
    case '3': startManual(0, -1); break;
    case '2': startManual(1, 1); break;
    case '4': startManual(1, -1); break;
    default: break;
  }
}

void echoChanged() {
  if (!echoListening) return;
  if (digitalRead(ECHO_PIN) == HIGH) {
    echoRiseUs = static_cast<uint32_t>(micros());
    echoRisingSeen = true;
  } else if (echoRisingSeen) {
    echoFinishedUs = static_cast<uint32_t>(micros());
    echoPulseUs = echoFinishedUs - echoRiseUs;
    echoReady = true;
    echoListening = false;
  }
}

void recordSonar(int16_t cm, uint32_t now) {
  sonarResultAt = now;
  sonarValid = cm >= 2 && cm <= 400;
  distanceCm = sonarValid ? cm : -1;
  if (!sonarValid || cm <= OBSTACLE_CM) {
    clearanceOpen = false;
    clearanceCount = 0;
  } else if (cm >= CLEAR_CM) {
    if (clearanceCount < 2) ++clearanceCount;
    if (clearanceCount >= 2) clearanceOpen = true;
  } else {
    clearanceCount = 0;  // Zone 21..24 cm : conserver l'etat du verrou.
  }
}

void serviceSonar(uint32_t now) {
  bool ready;
  uint32_t pulse;
  uint32_t finished;
  noInterrupts();
  ready = echoReady;
  pulse = echoPulseUs;
  finished = echoFinishedUs;
  echoReady = false;
  interrupts();
  if (sonarPending && ready) {
    sonarPending = false;
    // Fenetre physique 2..400 cm ; tout echo hors plage vaut indisponible.
    const bool withinDeadline = finished - sonarStartedUs <= SONAR_TIMEOUT_US;
    recordSonar(withinDeadline && pulse >= 116UL && pulse <= 23200UL
                ? static_cast<int16_t>((pulse + 29UL) / 58UL) : -1, now);
  } else if (sonarPending && static_cast<uint32_t>(micros()) - sonarStartedUs >= SONAR_TIMEOUT_US) {
    noInterrupts();
    echoListening = false;
    echoReady = false;
    interrupts();
    sonarPending = false;
    recordSonar(-1, now);
  }
  if (!sonarPending && now - sonarPingAt >= SONAR_PERIOD_MS) {
    sonarPingAt = now;
    noInterrupts();
    echoReady = false;
    echoRisingSeen = false;
    echoListening = true;
    interrupts();
    sonarStartedUs = static_cast<uint32_t>(micros());
    sonarPending = true;
    digitalWrite(TRIG_PIN, HIGH);
    delayMicroseconds(10);  // Seule attente : impulsion TRIG de 10 us, jamais l'echo.
    digitalWrite(TRIG_PIN, LOW);
  }
}

int16_t freshDistance(uint32_t now) {
  return sonarValid && now - sonarResultAt < SONAR_STALE_MS ? distanceCm : -1;
}

void serviceLight(uint32_t now) {
  if (now - lightSampleAt < LIGHT_SAMPLE_MS) return;
  lightSampleAt = now;
  lightRaw[0] = analogRead(A0);
  lightRaw[1] = analogRead(A1);
  for (uint8_t side = 0; side < 2; ++side) {
    const int16_t target = lightRaw[side] * 8;
    lightFilteredQ3[side] += (target - lightFilteredQ3[side]) / 4;
    if (activity == FOLLOW && calibrating) calibrationSum[side] += lightRaw[side];
  }
  if (activity == FOLLOW && calibrating) ++calibrationSamples;
}

uint16_t normalizedLight(uint8_t side) {
  const int16_t filtered = (lightFilteredQ3[side] + 4) / 8;
  const int16_t rise = lightRises ? filtered - baseline[side] : baseline[side] - filtered;
  if (rise <= 0) return 0;
  uint16_t headroom = lightRises ? 1023 - baseline[side] : baseline[side];
  if (headroom < 32) headroom = 32;
  const uint32_t scaled = static_cast<uint32_t>(rise) * 1023UL / headroom;
  return scaled > 1023UL ? 1023 : static_cast<uint16_t>(scaled);
}

void setWheelRunning(uint8_t motor, bool run, uint32_t now) {
  if (!run) {
    if (wheels[motor].running || wheels[motor].energized) releaseMotor(motor);
  } else if (!wheels[motor].running) {
    wheels[motor].running = true;
    wheels[motor].intervalMs = START_STEP_MS;
    wheels[motor].phaseAt = now;
    wheels[motor].accelerationAt = now;
  }
}

void setLogicalWheels(bool left, bool right, uint32_t now) {
  setWheelRunning(p1IsLeft ? 0 : 1, left, now);
  setWheelRunning(p1IsLeft ? 1 : 0, right, now);
}

void serviceWheel(uint8_t motor, int8_t direction, uint32_t now) {
  WheelState &wheel = wheels[motor];
  if (!wheel.running) return;
  if (wheel.intervalMs > CRUISE_STEP_MS && now - wheel.accelerationAt >= ACCELERATION_MS) {
    --wheel.intervalMs;
    wheel.accelerationAt = now;
  }
  if (now - wheel.phaseAt >= wheel.intervalMs) {
    emitHalfStep(motor, direction);
    wheel.phaseAt = now;
  }
}

void serviceFollow(uint32_t now) {
  if (activity != FOLLOW) return;
  if (now - keepaliveAt >= KEEPALIVE_MS || now - followStartedAt >= FOLLOW_LIMIT_MS) {
    finishFollow();
    return;
  }
  if (calibrating) {
    if (now - followStartedAt < CALIBRATION_MS) return;
    for (uint8_t side = 0; side < 2; ++side) {
      baseline[side] = calibrationSamples ? calibrationSum[side] / calibrationSamples : lightRaw[side];
      lightFilteredQ3[side] = baseline[side] * 8;
    }
    calibrating = false;
  }
  if (freshDistance(now) < 0) {
    clearanceOpen = false;
    clearanceCount = 0;
    setLogicalWheels(false, false, now);
    currentMode = CAPTEUR;
    return;
  }
  if (!clearanceOpen) {
    setLogicalWheels(false, false, now);
    currentMode = OBSTACLE;
    return;
  }
  const uint16_t left = normalizedLight(0);
  const uint16_t right = normalizedLight(1);
  const uint16_t brightest = left > right ? left : right;
  if (!lightPresent && brightest >= LIGHT_ON) lightPresent = true;
  else if (lightPresent && brightest < LIGHT_OFF) lightPresent = false;
  if (!lightPresent) {
    setLogicalWheels(false, false, now);
    steering = 0;
    currentMode = ATTENTE_LUMIERE;
    return;
  }
  const int16_t difference = static_cast<int16_t>(left) - static_cast<int16_t>(right);
  if (difference > TURN_ON) steering = -1;
  else if (difference < -TURN_ON) steering = 1;
  else if (difference > -TURN_OFF && difference < TURN_OFF) steering = 0;
  // Lumiere a gauche : roue gauche liberee, roue droite en avant (et inversement).
  setLogicalWheels(steering != -1, steering != 1, now);
  currentMode = steering < 0 ? GAUCHE : steering > 0 ? DROITE : AVANCE;
  serviceWheel(p1IsLeft ? 0 : 1, invertLeft ? -1 : 1, now);
  serviceWheel(p1IsLeft ? 1 : 0, invertRight ? -1 : 1, now);
}

const char *modeName() {
  switch (currentMode) {
    case CALIBRATION: return "CALIBRATION";
    case ATTENTE_LUMIERE: return "ATTENTE_LUMIERE";
    case AVANCE: return "AVANCE";
    case GAUCHE: return "GAUCHE";
    case DROITE: return "DROITE";
    case OBSTACLE: return "OBSTACLE";
    case CAPTEUR: return "CAPTEUR";
    default: return "STOP";
  }
}

void serviceStatus(uint32_t now) {
  if (now - statusAt < STATUS_MS) return;
  statusAt = now;
  char line[80];
  snprintf(line, sizeof(line), "ETAT G=%u D=%u CM=%d MODE=%s",
           static_cast<unsigned int>(lightRaw[0]), static_cast<unsigned int>(lightRaw[1]),
           freshDistance(now), modeName());
  queueLine(line);
}

void setup() {
  for (uint8_t pin = 5; pin <= 10; ++pin) {
    digitalWrite(pin, LOW);
    pinMode(pin, OUTPUT);
  }
  for (uint8_t motor = 0; motor < 2; ++motor) {
    for (uint8_t coil = 0; coil < 4; ++coil) {
      digitalWrite(MOTOR_PINS[motor][coil], LOW);
      pinMode(MOTOR_PINS[motor][coil], OUTPUT);
    }
  }
  allOutputsOff();
  digitalWrite(TRIG_PIN, LOW);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(A0, INPUT);
  pinMode(A1, INPUT);
  lightRaw[0] = analogRead(A0);
  lightRaw[1] = analogRead(A1);
  lightFilteredQ3[0] = lightRaw[0] * 8;
  lightFilteredQ3[1] = lightRaw[1] * 8;
  attachInterrupt(digitalPinToInterrupt(ECHO_PIN), echoChanged, CHANGE);
  Serial.begin(9600);
  announceProtocol();
  const uint32_t now = static_cast<uint32_t>(millis());
  lightSampleAt = statusAt = now;
  sonarPingAt = now - SONAR_PERIOD_MS;
}

void loop() {
  const uint32_t now = static_cast<uint32_t>(millis());
  serviceSerialInput(now);
  serviceSonar(now);
  serviceLight(now);
  serviceManual(now);
  serviceFollow(now);
  serviceStatus(now);
  serviceSerialOutput();
}
