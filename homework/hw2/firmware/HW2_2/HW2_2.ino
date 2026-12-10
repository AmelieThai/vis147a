// VIS 147A - HW2 2 - Reference sketch for Amelie Thai
const byte RED = 9, GREEN = 10, BLUE = 11;
const bool COMMON_ANODE = false;

void setRGB(int r, int g, int b) {
  if (COMMON_ANODE) {
    r = 255 - r;
    g = 255 - g;
    b = 255 - b;
  }
  analogWrite(RED, r);
  analogWrite(GREEN, g);
  analogWrite(BLUE, b);
}

void setup() {
  pinMode(RED, OUTPUT);
  pinMode(GREEN, OUTPUT);
  pinMode(BLUE, OUTPUT);
  setRGB(0, 0, 0);
}

void loop() {
  int phase = map(analogRead(A0), 0, 1023, 0, 765);
  if (phase < 255) {
    setRGB(255 - phase, phase, 0);
  } else if (phase < 510) {
    int x = phase - 255;
    setRGB(0, 255 - x, x);
  } else {
    int x = phase - 510;
    setRGB(x, 0, 255 - x);
  }
  delay(10);
}
