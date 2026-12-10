/*
  The Storm Within - Uno principal,8 LED arc-en-ciel et HP8Ohm sans ampli.
  Le potentiometre pilote la couleur de base ET la vitesse de l'arc-en-ciel.
  Un clap lance un orage3s :3lueurs fondues240ms espacees1s, puis arc-en-ciel.
  Le minimum physique et la commandeS coupent immediatement les effets.

  BRANCHER HORS TENSION :
  A0 : GPIO10 du pont micro C3 ->1kOhm ->A0 ; rappel10kOhm A0 ->GND.
  A1 : curseur potentiometre10k ; extremites5V/GND.
  D6 ->330Ohm ->DIN des8LED ;5V/GND communs, luminosite20/255 maximum.
  D9 ->330Ohm -> + condensateur100uF (>=6,3V) -> - condensateur
  ->HP8Ohm ->GND. La resistance et le condensateur restent obligatoires.
  Son discret sans amplificateur ; les frequences650-1090Hz ne garantissent pas
  un volume suffisant pour une salle. Aucun branchement audio de D9 vers C3.
  MicroC3 : SCK6/WS7/SD20, VDD3V3, L/RGND ; firmware MicroI2SBridgeC3 micro seul.
  C3 alimente par entree5V depuis Uno5V REGULE, apres verification de la carte.
  Pour programmer C3 seul : debrancher les3liaisons Uno (5V/GND/A0), USB C3 seul.

  Premier test : USB Uno SEUL, pile9V et USB C3 debranches.
  Pile9V uniquement sur entree d'alimentation Uno ; courant/temperature et
  ventilation sous coton restent a verifier avant usage porte.
  Boot/apresS : passer d'abord le potentiometre au minimum coteGND, puis monter.
  Serie115200 optionnelle :S arret, H aide, ? etat. Aucun ordinateur requis.
*/
#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include <stdio.h>
#include "StormLogicUno.h"

const uint8_t MIC_PULSE_PIN = A0, POT_PIN = A1;
const uint8_t PIXEL_PIN = 6, SPEAKER_PIN = 9;
const uint8_t PIXEL_COUNT = 8, MAX_BRIGHTNESS = 20;
Adafruit_NeoPixel pixels(PIXEL_COUNT, PIXEL_PIN, NEO_GRB + NEO_KHZ800);
storm_uno::Controller controller;
storm_uno::Outputs written = {};
bool outputsInitialized = false, helpPending = false, statusPending = false;
uint32_t pixelAt = 0;

const char *modeName() {
  switch (controller.mode) {
    case storm_uno::ARC_EN_CIEL: return "ARC_EN_CIEL";
    case storm_uno::ORAGE: return "ORAGE";
    default: return "REPOS";
  }
}

bool colorsChanged(const storm_uno::Outputs &a, const storm_uno::Outputs &b) {
  for (uint8_t index = 0; index < PIXEL_COUNT; ++index)
    if (a.pixels[index].r != b.pixels[index].r || a.pixels[index].g != b.pixels[index].g ||
        a.pixels[index].b != b.pixels[index].b) return true;
  return false;
}

void writeOutputs(uint32_t now, bool force = false) {
  const storm_uno::Outputs &next = controller.out;
  if (!outputsInitialized || next.soundHz != written.soundHz) {
    if (next.soundHz) tone(SPEAKER_PIN, next.soundHz);
    else { noTone(SPEAKER_PIN); digitalWrite(SPEAKER_PIN, LOW); }
    written.soundHz = next.soundHz;
  }
  if ((force || !outputsInitialized || now - pixelAt >= 20) &&
      (force || !outputsInitialized || colorsChanged(next, written))) {
    pixels.setBrightness(MAX_BRIGHTNESS);
    for (uint8_t index = 0; index < PIXEL_COUNT; ++index) {
      const storm_uno::Pixel &color = next.pixels[index];
      pixels.setPixelColor(index, color.r, color.g, color.b);
      written.pixels[index] = color;
    }
    pixels.show();  //8pixels~240us, au plus50fois/s sauf arret prioritaire.
    pixelAt = now;
  }
  outputsInitialized = true;
}

bool readSerial(uint32_t now) {
  bool stopped = false;
  for (uint8_t count = 0; count < 32 && Serial.available() > 0; ++count) {
    char command = static_cast<char>(Serial.read());
    if (command >= 'a' && command <= 'z') command -= 'a' - 'A';
    if (command == 'S') {
      controller.stop(now);
      writeOutputs(now, true);
      stopped = true;
      statusPending = true;
    } else if (command == 'H') helpPending = true;
    else if (command == '?') statusPending = true;
  }
  return stopped;
}

void writeSerial() {
  if (helpPending && Serial.availableForWrite() >= 53) {
    Serial.println(F("S=arret; puis pot REPOS pour reprendre; ?=etat"));
    helpPending = false;
  }
  if (statusPending) {
    char line[64];
    const int length = snprintf(line, sizeof(line), "P=%u MIC=%u MODE=%s PRET=%u SON=%u MH=%u",
      controller.potFiltered, controller.micRaw, modeName(), controller.armed ? 1U : 0U,
      controller.out.soundHz ? 1U : 0U, controller.micHigh ? 1U : 0U);
    if (length > 0 && length < static_cast<int>(sizeof(line)) && Serial.availableForWrite() >= length + 2) {
      Serial.println(line);
      statusPending = false;
    }
  }
}

void setup() {
  digitalWrite(SPEAKER_PIN, LOW);
  pinMode(SPEAKER_PIN, OUTPUT);
  pinMode(MIC_PULSE_PIN, INPUT);
  pinMode(POT_PIN, INPUT);
  pixels.begin();
  pixels.setBrightness(MAX_BRIGHTNESS);
  pixels.clear(); pixels.show();
  const uint32_t now = millis();
  controller.begin(now, analogRead(POT_PIN), analogRead(MIC_PULSE_PIN));
  writeOutputs(now, true);
  Serial.begin(115200);
  helpPending = true;
}

void loop() {
  const uint32_t now = millis();
  const bool stopped = readSerial(now);
  if (!stopped) controller.update(now, analogRead(POT_PIN), analogRead(MIC_PULSE_PIN));
  const bool stopColors = controller.mode == storm_uno::REPOS && outputsInitialized &&
    colorsChanged(controller.out, written);
  writeOutputs(now, stopColors);
  writeSerial();
}
