// VIS 147A - HW3 part 1 - Amelie Thai
// Arduino Uno R3, HC-SR04, three separate LEDs.
// Each LED needs its own 220-ohm series resistor.
const byte TRIG = 9;
const byte ECHO = 10;
const byte RED_LED = 4;
const byte GREEN_LED = 5;
const byte BLUE_LED = 6;

void showRange(byte range) {
  // Switch all channels off before selecting one.
  digitalWrite(RED_LED, LOW);
  digitalWrite(GREEN_LED, LOW);
  digitalWrite(BLUE_LED, LOW);
  if (range == 1) digitalWrite(RED_LED, HIGH);
  if (range == 2) digitalWrite(GREEN_LED, HIGH);
  if (range == 3) digitalWrite(BLUE_LED, HIGH);
}

void setup() {
  pinMode(TRIG, OUTPUT);
  digitalWrite(TRIG, LOW);
  pinMode(ECHO, INPUT);
  pinMode(RED_LED, OUTPUT);
  pinMode(GREEN_LED, OUTPUT);
  pinMode(BLUE_LED, OUTPUT);
  showRange(0);
  Serial.begin(9600);
}

void loop() {
  digitalWrite(TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG, LOW);

  unsigned long duration = pulseIn(ECHO, HIGH, 25000UL);
  float distance = duration / 58.0f;

  if (duration == 0 || distance < 2.0f || distance > 400.0f) {
    showRange(0);
    Serial.println("No valid distance");
  } else {
    if (distance < 10.0f) showRange(1);
    else if (distance < 20.0f) showRange(2);
    else if (distance < 40.0f) showRange(3);
    else showRange(0);
    Serial.print("Distance: ");
    Serial.print(distance, 1);
    Serial.println(" cm");
  }
  delay(60);
}
