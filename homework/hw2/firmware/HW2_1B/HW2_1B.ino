// VIS 147A - HW2 1B - Reference sketch for Amelie Thai
const byte LED1 = 8;
const byte LED2 = 12;
bool first = true;
unsigned long lastChange = 0;

void showLED(bool state) {
  digitalWrite(LED1, LOW);
  digitalWrite(LED2, LOW);
  digitalWrite(state ? LED1 : LED2, HIGH);
}

void setup() {
  pinMode(LED1, OUTPUT);
  pinMode(LED2, OUTPUT);
  showLED(first);
  lastChange = millis();
}

void loop() {
  int pot = analogRead(A0);
  unsigned long interval = map(pot, 0, 1023, 50, 1000);
  unsigned long now = millis();
  if (now - lastChange >= interval) {
    first = !first;
    showLED(first);
    lastChange = now;
  }
}
