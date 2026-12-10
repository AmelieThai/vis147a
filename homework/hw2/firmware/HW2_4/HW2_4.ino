// VIS 147A - HW2 4 - Reference sketch for Amelie Thai
const byte BUTTON = 2, LED = 8;
const unsigned long DEBOUNCE_MS = 30;
bool ledOn = false;
int lastRaw = HIGH;
int stable = HIGH;
unsigned long lastChange = 0;

void setup() {
  pinMode(BUTTON, INPUT_PULLUP);
  pinMode(LED, OUTPUT);
  digitalWrite(LED, LOW);
}

void loop() {
  int raw = digitalRead(BUTTON);
  unsigned long now = millis();

  if (raw != lastRaw) {
    lastChange = now;
  }
  if (now - lastChange >= DEBOUNCE_MS && raw != stable) {
    stable = raw;
    // Toggle only on a debounced press, not on release.
    if (stable == LOW) {
      ledOn = !ledOn;
      digitalWrite(LED, ledOn ? HIGH : LOW);
    }
  }
  lastRaw = raw;
}
