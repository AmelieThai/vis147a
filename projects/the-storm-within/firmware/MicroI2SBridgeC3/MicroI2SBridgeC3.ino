/*
  Micro I2S -> ESP32-C3 SuperMini -> impulsion vers Arduino Uno.
  Ce micro a les broches L/R, WS, SCK, SD, VDD, GND : ce n'est pas un micro AO.
  Compatible I2S type INMP441 ; modele exact non confirme. Aucun emotion reconnue.

  HORS TENSION : micro VDD -> C3 3V3, GND -> GND, L/R -> GND (gauche),
  SCK -> GPIO6, WS -> GPIO7, SD -> GPIO20/RX.
  C3 GPIO10 -> resistance1kOhm -> Uno A0 ; resistance10k A0 -> GND ; masses communes.
  L'Uno lit cette impulsion 3,3V avec son ADC, pas comme un HIGH5V garanti.
  Alimentation autonome : Uno5V REGULE -> entree5V du C3, apres verification
  du regulateur/de la carte SuperMini. Jamais9V, ni sortie3V3 de l'Uno vers C3.
  USB C3 et Uno/pile debranches pour cabler ; aucune double alimentation lors
  de l'usage. Pour programmer C3 seul : debrancher TROIS liaisons vers Uno
  (5V/GND/A0), puis USB C3 seul ; eviter toute alimentation par un GPIO.
  Micro alimente en3,3V uniquement ; aucun signal5V vers les GPIO C3.

  Sortie LOW au demarrage, pendant2s de calibration, ou sans donnees valides.
  Un pic sonore produit50ms HIGH ; retour au calme et delai1,5s obligatoires.
  WiFi/Bluetooth jamais initialises ; CPU80MHz. Serie115200 facultative.
  Courant et temperature du montage9V sous coton restent a verifier physiquement.
*/
#include <Arduino.h>
#include <ESP_I2S.h>
#include <driver/i2s_std.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "MicBridgeLogic.h"

const uint8_t MIC_SCK_PIN = 6, MIC_WS_PIN = 7, MIC_DATA_PIN = 20;
const uint8_t CLAP_PIN = 10;
I2SClass microphone;
mic_bridge::StereoFrameDecoder frames;
mic_bridge::Detector detector;
bool microphoneReady = false, collecting = false;
uint32_t windowAt = 0, statusAt = 0;
int16_t minimumSample = 32767, maximumSample = -32768;
uint16_t windowSamples = 0;
int32_t lastError = 0;
uint32_t diagnosticSamples = 0;
uint64_t diagnosticSquares = 0;
int16_t diagnosticMinimum = 32767, diagnosticMaximum = -32768;
char tx[256];
uint16_t txRead = 0, txWrite = 0, txUsed = 0;

void resetWindow() {
  collecting = false;
  windowSamples = 0;
  minimumSample = 32767;
  maximumSample = -32768;
}

void consumeSample(int16_t sample, uint32_t now) {
  ++diagnosticSamples;
  diagnosticSquares += static_cast<int64_t>(sample) * sample;
  if (sample < diagnosticMinimum) diagnosticMinimum = sample;
  if (sample > diagnosticMaximum) diagnosticMaximum = sample;
  if (!collecting) {
    collecting = true;
    windowAt = now;
    minimumSample = maximumSample = sample;
    windowSamples = 1;
  } else {
    if (sample < minimumSample) minimumSample = sample;
    if (sample > maximumSample) maximumSample = sample;
    if (windowSamples < 65535) ++windowSamples;
  }
  if (now - windowAt >= 20) {
    const uint32_t rawPeak = static_cast<int32_t>(maximumSample) - minimumSample;
    const uint16_t normalized = rawPeak / 64 > 1023 ? 1023 : rawPeak / 64;
    detector.window(normalized, windowSamples, now);
    resetWindow();
  }
}

void readMicrophone(uint32_t now) {
  if (!microphoneReady) return;
  uint8_t bytes[512];  // Une lecture bornee ; aucune attente des echantillons.
  size_t received = 0;
  const esp_err_t result = i2s_channel_read(microphone.rxChan(), bytes, sizeof(bytes), &received, 0);
  if (result != ESP_OK && result != ESP_ERR_TIMEOUT) {
    lastError = result;
    microphoneReady = false;
    detector.fail(now);
    resetWindow();
    frames.reset();
    return;
  }
  if (received > sizeof(bytes)) received = sizeof(bytes);
  // ESP_ERR_TIMEOUT peut contenir une lecture partielle exploitable.
  for (size_t n = 0; n < received; ++n) {
    int16_t left;
    if (frames.append(bytes[n], left)) consumeSample(left, now);
  }
}

void queueStatus(uint32_t now) {
  if (now - statusAt < 500) return;
  statusAt = now;
  const uint32_t rawPeak = diagnosticSamples
    ? static_cast<int32_t>(diagnosticMaximum) - diagnosticMinimum : 0;
  const uint32_t rms = diagnosticSamples
    ? static_cast<uint32_t>(sqrt(static_cast<double>(diagnosticSquares) / diagnosticSamples)) : 0;
  const char *state = !microphoneReady ? "ERREUR_I2S" : !detector.healthy ? "SANS_DONNEES"
    : diagnosticSamples && diagnosticMinimum == diagnosticMaximum ? "CONSTANT"
    : detector.calibrating ? "CALIBRATION" : "OK";
  char line[180];
  const int length = snprintf(line, sizeof(line),
    "MICBRIDGE MIC=%u SEUIL=%u BRUIT=%u CAL=%u PULSE=%u N=%lu RAW=%lu RMS=%lu ETAT=%s ERR=%ld\r\n",
    detector.peak, detector.threshold, detector.noise, detector.calibrating ? 1U : 0U,
    detector.pulse ? 1U : 0U, static_cast<unsigned long>(diagnosticSamples),
    static_cast<unsigned long>(rawPeak), static_cast<unsigned long>(rms), state,
    static_cast<long>(lastError));
  if (length > 0 && length < static_cast<int>(sizeof(line)) && length <= sizeof(tx) - txUsed) {
    for (int n = 0; n < length; ++n) {
      tx[txWrite] = line[n];
      txWrite = (txWrite + 1) % sizeof(tx);
      ++txUsed;
    }
  }
  diagnosticSamples = 0;
  diagnosticSquares = 0;
  diagnosticMinimum = 32767;
  diagnosticMaximum = -32768;
}

void writeSerial() {
  int room = Serial.availableForWrite();
  while (room-- > 0 && txUsed) {
    Serial.write(static_cast<uint8_t>(tx[txRead]));
    txRead = (txRead + 1) % sizeof(tx);
    --txUsed;
  }
}

void setup() {
  digitalWrite(CLAP_PIN, LOW);
  pinMode(CLAP_PIN, OUTPUT);
  setCpuFrequencyMhz(80);
  Serial.begin(115200);  // Aucun while(!Serial), fonctionnement sans ordinateur.
  detector.begin(static_cast<uint32_t>(millis()));
  microphone.setPins(MIC_SCK_PIN, MIC_WS_PIN, -1, MIC_DATA_PIN);
  // Deux slots32bits =64BCLK/fs, avec L/R=GND dans le slot gauche.
  microphoneReady = microphone.begin(I2S_MODE_STD, 16000, I2S_DATA_BIT_WIDTH_32BIT,
                                    I2S_SLOT_MODE_STEREO);
  if (!microphoneReady) detector.fail(static_cast<uint32_t>(millis()));
}

void loop() {
  const uint32_t now = static_cast<uint32_t>(millis());
  const bool wasHealthy = detector.healthy;
  detector.tick(now);
  if (wasHealthy && !detector.healthy) { resetWindow(); frames.reset(); }
  readMicrophone(now);
  detector.tick(now);
  digitalWrite(CLAP_PIN, detector.pulse ? HIGH : LOW);
  queueStatus(now);
  writeSerial();
}
