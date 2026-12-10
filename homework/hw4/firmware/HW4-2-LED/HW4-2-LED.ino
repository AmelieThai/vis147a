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
  Serial.println(F("HW4 - 8 LED avec 74HC595 - D12 DATA, D11 LATCH, D9 CLOCK"));
  delay(500);
}

void loop() {
  Serial.println(F("Sequence 1 : LED une par une, de 1 a 8"));
  for (byte led = 0; led < 8; led++) {
    showLeds((byte)(1U << led));
    delay(300);
  }
  showLeds(0);
  delay(300);

  Serial.println(F("Sequence 2 : allumage progressif des 8 LED"));
  byte pattern = 0;
  for (byte led = 0; led < 8; led++) {
    pattern |= (byte)(1U << led);
    showLeds(pattern);
    delay(250);
  }

  Serial.println(F("Sequence 3 : les 8 LED clignotent trois fois"));
  for (byte flash = 0; flash < 3; flash++) {
    showLeds(0);
    delay(250);
    showLeds(255);
    delay(250);
  }
  showLeds(0);
  delay(700);
}
