/*
  VIS 147A - Drone enchaine - mise en service de quatre moteurs ON/OFF.
  Nano classique ATmega328P, logique 5 V. Aucun capteur ni condensateur.
  Nano alimente par USB ; moteurs par batterie 1S compatible, GND commun.
  M1 avant gauche D3, M2 avant droit D9,
  M3 arriere gauche D10, M4 arriere droit D11.
  Chaque sortie -> 330 ohms -> G du IRLZ44N ; 10 kohms entre G et S.
  Chaque moteur a sa diode SB560/SR560, bague vers moteur +.

  Essais SANS HELICES, moteurs fixes. Batterie 1S compatible, pas le 5 V du Nano.
  Moniteur serie 115200 bauds, fin de ligne Nouvelle ligne ou NL + CR.
  1, 2, 3 ou 4 puis Entree : le moteur choisi fonctionne 1 seconde.
  A puis Entree : les quatre moteurs ensemble pendant 10 secondes.
  0 ou ! : arret immediat demande, sans attendre Entree.
  ? : identification et etat, sans action sur les moteurs.
  Toute nouvelle commande moteur est ignoree pendant un essai en cours.
  setup() met les quatre sorties a LOW ; aucun demarrage automatique.
  Pas de mesure de courant, de batterie ou de vitesse ; aucune regulation.
*/

const char VERSION[] = "DRONE_4M_ONOFF_TEST_v3";
const uint8_t PINS_MOTEURS[] = {3, 9, 10, 11};
const uint8_t NOMBRE_MOTEURS = sizeof(PINS_MOTEURS) / sizeof(PINS_MOTEURS[0]);
// Valeur speciale : un essai de tous les moteurs, jamais un index de broche.
const uint8_t TOUS_LES_MOTEURS = NOMBRE_MOTEURS;
const unsigned long DUREE_INDIVIDUELLE_MS = 1000;
const unsigned long DUREE_ENSEMBLE_MS = 10000;
const unsigned long EXPIRATION_COMMANDE_MS = 2000;
int8_t moteurActif = -1;
unsigned long debutEssaiMs = 0;
unsigned long dureeEssaiMs = DUREE_INDIVIDUELLE_MS;
char commandeEnAttente = 0;
bool ligneInvalide = false;
unsigned long debutCommandeMs = 0;

void effacerCommande() {
  commandeEnAttente = 0;
  ligneInvalide = false;
}

void arreterTous() {
  for (uint8_t i = 0; i < NOMBRE_MOTEURS; i++) {
    digitalWrite(PINS_MOTEURS[i], LOW);
  }
  digitalWrite(LED_BUILTIN, LOW);
  moteurActif = -1;
}

void afficherEtat() {
  Serial.println(VERSION);
  for (uint8_t i = 0; i < NOMBRE_MOTEURS; i++) {
    Serial.print('M'); Serial.print(i + 1);
    Serial.print(F("=D")); Serial.print(PINS_MOTEURS[i]);
    Serial.print(digitalRead(PINS_MOTEURS[i]) == HIGH ? F(":ON ") : F(":OFF "));
  }
  Serial.println();
}

void demarrerEssai(uint8_t moteur) {
  if (moteur > TOUS_LES_MOTEURS) return;
  if (moteurActif >= 0) {
    Serial.println(F("IGNORE : attendre la fin de l'essai ou envoyer 0."));
    return;
  }
  arreterTous();
  moteurActif = moteur;
  dureeEssaiMs = (moteur == TOUS_LES_MOTEURS) ? DUREE_ENSEMBLE_MS : DUREE_INDIVIDUELLE_MS;
  debutEssaiMs = millis();
  if (moteur == TOUS_LES_MOTEURS) {
    for (uint8_t i = 0; i < NOMBRE_MOTEURS; i++) {
      digitalWrite(PINS_MOTEURS[i], HIGH);
    }
  } else {
    digitalWrite(PINS_MOTEURS[moteur], HIGH);
  }
  digitalWrite(LED_BUILTIN, HIGH);
  if (moteur == TOUS_LES_MOTEURS) {
    Serial.print(F("M1 M2 M3 M4"));
  } else {
    Serial.print('M'); Serial.print(moteur + 1);
  }
  Serial.print(F(" ON - arret automatique dans "));
  Serial.print(dureeEssaiMs / 1000);
  Serial.println(F(" s."));
  afficherEtat();
}

void recevoir(char c) {
  if (c == '0' || c == '!') {
    arreterTous();
    effacerCommande();
    Serial.println(F("STOP : tous les moteurs OFF."));
    return;
  }
  if (c == '?') {
    effacerCommande();
    afficherEtat();
    return;
  }
  if (c == '\n' || c == '\r') {
    if (!ligneInvalide && commandeEnAttente >= '1' && commandeEnAttente <= '4') {
      demarrerEssai(commandeEnAttente - '1');
    } else if (!ligneInvalide && commandeEnAttente == 'A') {
      demarrerEssai(TOUS_LES_MOTEURS);
    } else if (ligneInvalide) {
      Serial.println(F("Commande invalide : envoyer 1 a 4 ou A, puis Entree."));
    }
    effacerCommande();
    return;
  }
  if (commandeEnAttente == 0 && !ligneInvalide &&
      ((c >= '1' && c <= '4') || c == 'A' || c == 'a')) {
    commandeEnAttente = (c == 'a') ? 'A' : c;
    debutCommandeMs = millis();
  } else {
    if (commandeEnAttente == 0 && !ligneInvalide) debutCommandeMs = millis();
    ligneInvalide = true;
  }
}

void setup() {
  for (uint8_t i = 0; i < NOMBRE_MOTEURS; i++) {
    digitalWrite(PINS_MOTEURS[i], LOW);
    pinMode(PINS_MOTEURS[i], OUTPUT);
  }
  digitalWrite(LED_BUILTIN, LOW);
  pinMode(LED_BUILTIN, OUTPUT);
  arreterTous();
  Serial.begin(115200);
  afficherEtat();
  Serial.println(F("SANS HELICES | 1..4 + Entree: 1 s | A + Entree: tous 10 s | 0: stop | ?: etat"));
}

void loop() {
  unsigned long maintenant = millis();
  if (moteurActif >= 0 && maintenant - debutEssaiMs >= dureeEssaiMs) {
    arreterTous();
    effacerCommande();
    Serial.println(F("FIN ESSAI : tous les moteurs OFF."));
  }
  if ((commandeEnAttente != 0 || ligneInvalide) &&
      maintenant - debutCommandeMs >= EXPIRATION_COMMANDE_MS) {
    effacerCommande();
  }
  if (Serial.available() > 0) recevoir(Serial.read());
}
