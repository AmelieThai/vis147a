#include <DHT.h>

// TEST PROVISOIRE : les couleurs de ce test ne representent pas des mesures.
// DHT11 DATA D2 ; LED simples D4/D5/D6 ; RGB cathode commune D9/D10/D11.
const byte LED_PINS[] = {4, 5, 6, 9, 10, 11};
DHT dht(2, DHT11);

void allOff() {
  for (byte i = 0; i < 6; i++) digitalWrite(LED_PINS[i], LOW);
}

void setup() {
  Serial.begin(9600);
  for (byte i = 0; i < 6; i++) pinMode(LED_PINS[i], OUTPUT);
  allOff();
  dht.begin();
  Serial.println(F("TEST PROVISOIRE HW3 montage 2"));
  delay(2000);
}

void loop() {
  Serial.println(F("Test LED simples : rouge D4, verte D5, bleue D6"));
  Serial.println(F("Puis RGB : rouge D9, vert D10, bleu D11"));
  for (byte i = 0; i < 6; i++) {
    allOff();
    digitalWrite(LED_PINS[i], HIGH);
    Serial.print(F("LED active sur D"));
    Serial.println(LED_PINS[i]);
    delay(1000);
  }
  allOff();

  pinMode(2, INPUT_PULLUP);
  delay(10);
  Serial.print(F("Etat DATA au repos : "));
  Serial.println(digitalRead(2) == HIGH ? F("HIGH") : F("LOW"));
  float humidity = dht.readHumidity();
  float temperature = dht.readTemperature();
  if (isnan(humidity) || isnan(temperature)) {
    Serial.println(F("ECHEC DHT11 : aucune mesure valide sur D2."));
  } else {
    Serial.print(F("DHT11 OK : "));
    Serial.print(temperature);
    Serial.print(F(" C, "));
    Serial.print(humidity);
    Serial.println(F(" %"));
  }
  Serial.println(F("Pause 3 secondes, puis repetition du test."));
  delay(3000);
}
