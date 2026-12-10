/*
  VIS 147A — Drone enchaîné, un capteur par hélice
  Carte cible : Arduino Nano classique, ATmega328P, logique 5 V.
  Capteurs : quatre modules compatibles HC-SR04 à broches TRIG et ECHO.

  Bras            TRIG   ECHO    PWM vers la grille du MOSFET
  Avant gauche     D2     D4      D3
  Avant droit      D5     D6      D9
  Arrière gauche   D7     D8      D10
  Arrière droit    A0     A1      D11

  Chaque moteur 8520 a son propre étage MOSFET et sa diode de roue libre.
  Les capteurs prennent le 5 V régulé. Les quatre moteurs prennent leur
  alimentation sur le rail moteur 1S. Masse commune entre Nano et étages.

  Essai sur table : débrancher la batterie, retirer le cavalier qui relie
  le 5 V du Pololu au Nano et enlever les hélices. Alimenter le Nano par
  USB et ouvrir le moniteur série à 115200 bauds. Présenter un
  carton à chaque capteur. Vérifier le bras et la valeur PWM affichés.
  Ensuite débrancher l'USB, remettre le cavalier 5 V et tester sur batterie,
  toujours sans hélices.

  Option : pour un bandeau WS2812B 5 V GRB uniquement, installer la
  bibliothèque "Adafruit NeoPixel", régler le nombre de pixels ci-dessous
  et passer BANDEAU_WS2812B à 1. DIN du bandeau sur D12 via 330 ohms,
  alimentation 5 V dimensionnée pour les pixels et GND commun.
*/

#define BANDEAU_WS2812B 0
#if BANDEAU_WS2812B
#include <Adafruit_NeoPixel.h>
const uint16_t NOMBRE_PIXELS = 8;
Adafruit_NeoPixel bandeau(NOMBRE_PIXELS, 12, NEO_GRB + NEO_KHZ800);
#endif

const int DEMARRAGE_CM = 55;        // Déclenchement en approchant.
const int ARRET_CM = 60;            // Évite les à-coups au seuil.
const int DISTANCE_PROCHE_CM = 15;  // Vitesse maximale choisie dès 15 cm.
const uint8_t PWM_LOIN = 78;        // Échelle 0 à 255.
const uint8_t PWM_PROCHE = 135;     // Limite initiale à environ 53 %.
const uint16_t INTERVALLE_SONARS_MS = 65;
const unsigned long DELAI_ECHO_US = 8500;

struct Bras {
  const char *nom;
  uint8_t trig;
  uint8_t echo;
  uint8_t moteur;
};

const Bras bras[] = {
  {"AVG", 2, 4, 3},
  {"AVD", 5, 6, 9},
  {"ARG", 7, 8, 10},
  {"ARD", A0, A1, 11}
};
const uint8_t NOMBRE_BRAS = sizeof(bras) / sizeof(bras[0]);
uint8_t puissance[NOMBRE_BRAS] = {};
uint8_t prochainBras = 0;
unsigned long dernierTirMs = 0;

int mesurerDistanceCm(const Bras &b) {
  digitalWrite(b.trig, HIGH);
  delayMicroseconds(10);
  digitalWrite(b.trig, LOW);
  unsigned long duree = pulseIn(b.echo, HIGH, DELAI_ECHO_US);
  if (duree < 116) return -1;  // Silence ou mesure sous 2 cm.
  return (duree + 29) / 58;
}

uint8_t choisirPuissance(int distance, uint8_t anciennePuissance) {
  if (distance < 0 || distance >= ARRET_CM) return 0;
  if (anciennePuissance == 0 && distance > DEMARRAGE_CM) return 0;
  int position = constrain(distance, DISTANCE_PROCHE_CM, DEMARRAGE_CM);
  return map(position, DISTANCE_PROCHE_CM, DEMARRAGE_CM, PWM_PROCHE, PWM_LOIN);
}

void mettreAJourLumiere() {
  uint8_t maximum = 0;
  for (uint8_t i = 0; i < NOMBRE_BRAS; i++) {
    if (puissance[i] > maximum) maximum = puissance[i];
  }
  digitalWrite(LED_BUILTIN, maximum > 0);
#if BANDEAU_WS2812B
  // L'ambre s'intensifie selon le bras le plus sollicité.
  uint8_t ambre = map(maximum, 0, PWM_PROCHE, 0, 48);
  bandeau.fill(bandeau.Color(ambre, ambre / 3, 0));
  bandeau.show();
#endif
}

void setup() {
  for (uint8_t i = 0; i < NOMBRE_BRAS; i++) {
    pinMode(bras[i].moteur, OUTPUT);
    digitalWrite(bras[i].moteur, LOW);
    pinMode(bras[i].trig, OUTPUT);
    digitalWrite(bras[i].trig, LOW);
    pinMode(bras[i].echo, INPUT);
  }
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);
#if BANDEAU_WS2812B
  bandeau.begin();
  bandeau.clear();
  bandeau.show();
#endif
  Serial.begin(115200);
  Serial.println(F("Bras  Distance  PWM/255 | AVG/AVD = avant, ARG/ARD = arriere"));
}

void loop() {
  unsigned long maintenant = millis();
  if (maintenant - dernierTirMs < INTERVALLE_SONARS_MS) return;
  dernierTirMs = maintenant;

  uint8_t i = prochainBras;
  int distance = mesurerDistanceCm(bras[i]);
  puissance[i] = choisirPuissance(distance, puissance[i]);
  analogWrite(bras[i].moteur, puissance[i]);
  mettreAJourLumiere();

  Serial.print(bras[i].nom);
  Serial.print(F("  "));
  if (distance < 0) Serial.print(F("sans echo"));
  else {
    Serial.print(distance);
    Serial.print(F(" cm"));
  }
  Serial.print(F("  PWM="));
  Serial.println(puissance[i]);

  // Un seul sonar émet à la fois pour limiter les échos croisés.
  prochainBras = (i + 1) % NOMBRE_BRAS;
}
