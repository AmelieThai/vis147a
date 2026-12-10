#include <DHT.h>

// HW3 - Montage 2 : Vibe Thermometer, Arduino Uno.
// DHT11 : DATA -> D2, VCC -> 5V, GND -> GND.
// LED simples : D4 rouge, D5 verte, D6 bleue.
// RGB : D9 rouge, D10 vert, D11 bleu ; commun -> GND.
// Chaque couleur de LED a sa propre resistance de 220 ohms.
const byte DHT_PIN = 2;
const byte HUMIDITY_LOW_LED = 4;
const byte HUMIDITY_MEDIUM_LED = 5;
const byte HUMIDITY_HIGH_LED = 6;
const byte RGB_RED = 9;
const byte RGB_GREEN = 10;
const byte RGB_BLUE = 11;
const bool COMMON_ANODE = false;

// Seuils de demonstration choisis autour des mesures observees dans la piece.
// Ces categories sont propres au montage, pas des recommandations de confort.
const float COOL_C = 26.0;
const float HOT_C = 28.0;
const float LOW_HUMIDITY = 40.0;
const float HIGH_HUMIDITY = 57.0;

DHT dht(DHT_PIN, DHT11);

void setRgb(byte red, byte green, byte blue) {
  analogWrite(RGB_RED, COMMON_ANODE ? 255 - red : red);
  analogWrite(RGB_GREEN, COMMON_ANODE ? 255 - green : green);
  analogWrite(RGB_BLUE, COMMON_ANODE ? 255 - blue : blue);
}

void setHumidityLeds(bool low, bool medium, bool high) {
  digitalWrite(HUMIDITY_LOW_LED, low);
  digitalWrite(HUMIDITY_MEDIUM_LED, medium);
  digitalWrite(HUMIDITY_HIGH_LED, high);
}

void setup() {
  pinMode(HUMIDITY_LOW_LED, OUTPUT);
  pinMode(HUMIDITY_MEDIUM_LED, OUTPUT);
  pinMode(HUMIDITY_HIGH_LED, OUTPUT);
  pinMode(RGB_RED, OUTPUT);
  pinMode(RGB_GREEN, OUTPUT);
  pinMode(RGB_BLUE, OUTPUT);
  setHumidityLeds(false, false, false);
  setRgb(0, 0, 0);
  Serial.begin(9600);
  dht.begin();
  Serial.println(F("HW3 montage 2 - DHT11 / RGB / humidite"));
  delay(2000);
}

void loop() {
  float humidity = dht.readHumidity();
  float temperature = dht.readTemperature();

  if (isnan(humidity) || isnan(temperature)) {
    setHumidityLeds(false, false, false);
    setRgb(0, 0, 0);
    Serial.println(F("Erreur DHT11 : verifier DATA sur D2, 5V et GND."));
    delay(2000);
    return;
  }

  // Degrade bleu -> violet -> rouge entre 26 et 28 degres Celsius.
  float warmth = constrain((temperature - COOL_C) / (HOT_C - COOL_C), 0.0, 1.0);
  byte red = (byte)(255.0 * warmth + 0.5);
  setRgb(red, 0, 255 - red);

  bool low = humidity < LOW_HUMIDITY;
  bool high = humidity >= HIGH_HUMIDITY;
  setHumidityLeds(low, !low && !high, high);

  Serial.print(F("Temperature : "));
  Serial.print(temperature, 1);
  Serial.print(F(" C | Humidite : "));
  Serial.print(humidity, 1);
  Serial.print(F(" % | Niveau : "));
  if (low) Serial.println(F("faible (LED rouge)"));
  else if (high) Serial.println(F("eleve (LED bleue)"));
  else Serial.println(F("moyen (LED verte)"));

  // Le DHT11 ne doit pas etre interroge en continu.
  delay(2000);
}
