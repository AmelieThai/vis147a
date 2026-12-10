// VIS 147A - HW2 3 - Reference sketch for Amelie Thai
const byte BUZZER = 8;

void setup() {
  pinMode(BUZZER, OUTPUT);
  Serial.begin(9600);
}

void loop() {
  int pot = analogRead(A0);
  int light = analogRead(A1);
  long combined = (long)pot + light;
  int frequency = 100L + (3900L * combined) / 2046L;
  tone(BUZZER, frequency);

  Serial.print("Pot: ");
  Serial.print(pot);
  Serial.print("  Light: ");
  Serial.print(light);
  Serial.print("  Hz: ");
  Serial.println(frequency);
  delay(30);
}
