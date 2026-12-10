/*
  Drone enchaine - PREMIER ESSAI, un moteur, sans helice.
  Arduino Nano classique ATmega328P, logique 5 V, alimente par USB.
  Moteur a balais deux fils 8520, batterie 1S compatible avec le moteur.

  D3 -> resistance 270 ohms -> Gate IRLZ44N.
  Resistance 10 kohms entre Gate et Source.
  Source -> batterie (-) et GND Nano, en etoile.
  Drain -> borne moteur (-) ; borne moteur (+) -> batterie (+).
  Diode SB560/SR560 EN PARALLELE sur le moteur :
    bout avec bande (cathode) -> moteur (+), autre bout -> Drain.
  100 nF ceramique en parallele sur le moteur.
  470 uF, tension nominale >= 10 V, entre batterie (+) et (-),
    en respectant la polarite du condensateur.
  Ne pas relier batterie (+) au 5V ou au VIN du Nano.
  Courant moteur dans des fils/connexions soudes adaptes,
    pas dans une breadboard ou des fils Dupont.

  Batterie debranchee pendant le cablage et le televersement.
  Retirer l'helice et fixer le corps du moteur sans bloquer son axe.
  Moniteur serie : 115200 bauds.
    Envoyer 1 : moteur ON pendant 1 seconde, puis OFF automatiquement.
    Envoyer 0 : arret anticipe.
  Aucun moteur ne demarre automatiquement au lancement.
  Ce programme ne mesure ni le courant ni la tension de la batterie.
*/

const uint8_t MOTEUR = 3;
const uint8_t SORTIES_MOTEURS[] = {3, 9, 10, 11};
const unsigned long DUREE_ESSAI_MS = 1000;
bool moteurAllume = false;
unsigned long debutEssaiMs = 0;

void arreterMoteur() {
  digitalWrite(MOTEUR, LOW);
  digitalWrite(LED_BUILTIN, LOW);
  moteurAllume = false;
  Serial.println(F("OFF - moteur arrete."));
}

void setup() {
  for (uint8_t i = 0; i < sizeof(SORTIES_MOTEURS) / sizeof(SORTIES_MOTEURS[0]); i++) {
    digitalWrite(SORTIES_MOTEURS[i], LOW);
    pinMode(SORTIES_MOTEURS[i], OUTPUT);
  }
  digitalWrite(LED_BUILTIN, LOW);
  pinMode(LED_BUILTIN, OUTPUT);
  Serial.begin(115200);
  Serial.println(F("TEST SANS HELICE : 1 = ON durant 1 seconde ; 0 = OFF."));
}

void loop() {
  if (moteurAllume && millis() - debutEssaiMs >= DUREE_ESSAI_MS) {
    arreterMoteur();
  }

  if (Serial.available() > 0) {
    char commande = Serial.read();
    if (commande == '0') {
      arreterMoteur();
    } else if (commande == '1' && !moteurAllume) {
      debutEssaiMs = millis();
      moteurAllume = true;
      digitalWrite(MOTEUR, HIGH);
      digitalWrite(LED_BUILTIN, HIGH);
      Serial.println(F("ON - arret automatique dans 1 seconde."));
    }
  }
}
