// TEST PROVISOIRE : maintenir les 8 sorties du 74HC595 a HIGH.
// DATA D12 -> broche 14 ; LATCH D11 -> broche 12 ; CLOCK D9 -> broche 11.
// Broches 16 et 10 -> 5V ; 8 et 13 -> GND ; 9 non connectee.
// Chaque sortie -> resistance de 1 kohm -> anode LED ; cathode -> GND.
// Retablir HW4-2-LED apres resolution, avant la video du devoir.
const byte dataPin = 12;
const byte latchPin = 11;
const byte clockPin = 9;

void allOn() {
  digitalWrite(latchPin, LOW);
  shiftOut(dataPin, clockPin, MSBFIRST, (byte)255);
  digitalWrite(latchPin, HIGH);
}

void setup() {
  digitalWrite(dataPin, LOW);
  digitalWrite(clockPin, LOW);
  digitalWrite(latchPin, LOW);
  pinMode(dataPin, OUTPUT);
  pinMode(clockPin, OUTPUT);
  pinMode(latchPin, OUTPUT);
  Serial.begin(9600);
  allOn();
  Serial.println(F("HW4 - TEST PROVISOIRE : commande des 8 sorties HIGH en continu."));
}

void loop() {
  allOn();
  Serial.println(F("255 envoye. Verifier visuellement les LED ; aucune mesure de retour."));
  delay(1000);
}
