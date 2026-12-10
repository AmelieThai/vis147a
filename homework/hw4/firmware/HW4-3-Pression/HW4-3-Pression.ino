// VIS 147A - HW4 - Dispositif artistique : Pression interieure.
// Un geste transforme une lumiere reguliere en mouvement agite.
// Potentiometre 10 kohms : centre A0 ; extremites 5V et GND.
// 74HC595 : DATA D12 -> 14 ; LATCH D11 -> 12 ; CLOCK D9 -> 11.
// Broches 16 et 10 -> 5V ; 8 et 13 -> GND ; 9 libre.
// Sorties vers LED 1 a 8 : 15, 1, 2, 3, 4, 5, 6, 7.
// Une resistance de 1 kohm par LED, cathodes au GND.

const byte dataPin = 12;
const byte latchPin = 11;
const byte clockPin = 9;
const byte potPin = A0;

int filteredReading = 0;
byte activeMode = 255;
byte stepNumber = 0;
byte lastPattern = 0;
unsigned long lastSampleAt = 0;
unsigned long lastFrameAt = 0;
unsigned long lastReportAt = 0;
unsigned long frameIntervalMs = 450;

void showLeds(byte pattern) {
  digitalWrite(latchPin, LOW);
  shiftOut(dataPin, clockPin, MSBFIRST, pattern);
  digitalWrite(latchPin, HIGH);
}

void printMode(byte mode) {
  if (mode == 0) Serial.print(F("CALME"));
  else if (mode == 1) Serial.print(F("TENSION"));
  else Serial.print(F("AGITATION"));
}

void setup() {
  digitalWrite(dataPin, LOW);
  digitalWrite(latchPin, LOW);
  digitalWrite(clockPin, LOW);
  pinMode(dataPin, OUTPUT);
  pinMode(latchPin, OUTPUT);
  pinMode(clockPin, OUTPUT);
  pinMode(potPin, INPUT);
  showLeds(0);
  filteredReading = analogRead(potPin);
  randomSeed((unsigned long)filteredReading + micros());
  Serial.begin(9600);
  Serial.println(F("HW4 - Pression interieure : tourner le potentiometre sur A0."));
}

void loop() {
  unsigned long now = millis();
  if (now - lastSampleAt >= 10) {
    lastSampleAt = now;
    // Lisser les petites variations sans bloquer la lecture du geste.
    filteredReading = (7 * filteredReading + analogRead(potPin)) / 8;
  }

  byte mode = filteredReading < 342 ? 0 : (filteredReading < 684 ? 1 : 2);
  bool modeChanged = mode != activeMode;
  if (modeChanged) {
    activeMode = mode;
    stepNumber = 0;
  }

  if (modeChanged || now - lastFrameAt >= frameIntervalMs) {
    lastFrameAt = now;
    byte pattern;
    if (mode == 0) {
      // Calme : une seule lumiere fait un aller-retour lent et regulier.
      byte position = stepNumber <= 7 ? stepNumber : 14 - stepNumber;
      pattern = (byte)(1U << position);
      stepNumber = (stepNumber + 1) % 14;
      frameIntervalMs = map(filteredReading, 0, 341, 450, 280);
    } else if (mode == 1) {
      // Tension : la rangee se remplit, puis se vide comme une vague.
      byte count = stepNumber <= 8 ? stepNumber : 16 - stepNumber;
      pattern = count == 0 ? 0 : (byte)((1U << count) - 1U);
      stepNumber = (stepNumber + 1) % 16;
      frameIntervalMs = map(filteredReading, 342, 683, 260, 140);
    } else {
      // Agitation : motifs et intervalles irreguliers, plusieurs LED actives.
      do {
        pattern = (byte)random(1, 255);
      } while (pattern == lastPattern);
      unsigned long baseInterval = map(filteredReading, 684, 1023, 180, 100);
      frameIntervalMs = baseInterval + random(0, 81);
    }
    showLeds(pattern);
    lastPattern = pattern;
  }

  if (now - lastReportAt >= 500) {
    lastReportAt = now;
    Serial.print(F("A0: "));
    Serial.print(filteredReading);
    Serial.print(F(" | Pression: "));
    Serial.print(map(filteredReading, 0, 1023, 0, 100));
    Serial.print(F(" % | Mode: "));
    printMode(mode);
    Serial.println();
  }
}
