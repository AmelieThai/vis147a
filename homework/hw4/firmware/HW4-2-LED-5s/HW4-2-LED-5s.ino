// VIS 147A - HW4 - Deuxieme tutoriel : 8 LED avec un 74HC595.
// Arduino D12 -> broche 14 DATA du 74HC595.
// Arduino D11 -> broche 12 LATCH ; Arduino D9 -> broche 11 CLOCK.
// Broches 16 et 10 -> 5V ; broches 8 et 13 -> GND ; broche 9 libre.
// Sorties LED 1 a 8 : broches 15, 1, 2, 3, 4, 5, 6, 7.
// Chaque sortie -> resistance de 1 kohm -> anode de sa LED.
// Toutes les cathodes -> GND. Condensateur 100 nF entre 5V et GND.

const byte dataPin = 12;
const byte latchPin = 11;
const byte clockPin = 9;
const unsigned long ledDurationMs = 5000UL;

void showLeds(byte pattern) {
  digitalWrite(latchPin, LOW);
  shiftOut(dataPin, clockPin, MSBFIRST, pattern);
  digitalWrite(latchPin, HIGH);
}

void setup() {
  digitalWrite(dataPin, LOW);
  digitalWrite(latchPin, LOW);
  digitalWrite(clockPin, LOW);
  pinMode(dataPin, OUTPUT);
  pinMode(latchPin, OUTPUT);
  pinMode(clockPin, OUTPUT);
  showLeds(0);
  Serial.begin(9600);
  Serial.println(F("HW4 - Une LED a la fois, pendant 5 secondes, de 1 a 8."));
}

void loop() {
  for (byte led = 0; led < 8; led++) {
    // Chaque nouveau motif eteint la precedente et allume la suivante.
    showLeds((byte)(1U << led));
    Serial.print(F("LED "));
    Serial.print(led + 1);
    Serial.println(F(" allumee pendant 5 secondes"));
    delay(ledDurationMs);
  }
}
