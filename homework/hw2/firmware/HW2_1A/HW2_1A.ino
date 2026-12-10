// VIS 147A - HW2 1A - Reference sketch for Amelie Thai
const byte LED1 = 8;
const byte LED2 = 12;

void showLED(bool first) {
  // Break before make: the two LEDs can never be on together.
  digitalWrite(LED1, LOW);
  digitalWrite(LED2, LOW);
  digitalWrite(first ? LED1 : LED2, HIGH);
}

void setup() {
  pinMode(LED1, OUTPUT);
  pinMode(LED2, OUTPUT);
}

void loop() {
  showLED(true);
  delay(500);
  showLED(false);
  delay(500);
}
