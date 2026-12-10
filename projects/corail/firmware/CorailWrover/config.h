#pragma once
#include <stdint.h>

// Freenove ESP32-WROVER-E v3.0 : camera DEBRANCHEE hors tension,
// carte microSD RETIREE. Aucun pilote camera / SD / Wi-Fi n'est initialise.
namespace Config {
constexpr uint8_t LED_PIN = 18;
constexpr uint8_t PIXELS_PER_CORAL = 3;
constexpr uint8_t CORAL_COUNT = 16;
// Ordre physique depuis DIN : les 16 sections portent chacune trois LED.
// C01, C05 et C14 sont de nouveau equipees dans ce montage.
constexpr uint8_t LED_CORALS[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
constexpr uint8_t LED_CORAL_COUNT = sizeof(LED_CORALS) / sizeof(LED_CORALS[0]);
constexpr uint16_t PIXEL_COUNT = LED_CORAL_COUNT * PIXELS_PER_CORAL;
constexpr uint16_t NO_PIXEL = UINT16_MAX;
constexpr uint8_t BRIGHTNESS = 255;  // maximum demande par utilisateur, source5V>=3A declaree
constexpr uint8_t SERVO_PINS[2] = {13, 14};
constexpr uint8_t SERVO_CHANNELS[2] = {0, 1};
constexpr uint8_t SERVO_RESOLUTION = 16;
// Angles logiciels ; la rotation physique des SG90 reste a verifier.
constexpr uint8_t SERVO_MIN = 45, SERVO_CENTER = 90, SERVO_MAX = 135;
constexpr uint8_t SERVO_EXCURSION = 45;
// Rampe bornee, sans changement des impulsions1000..2000us.
constexpr uint16_t SERVO_UPDATE_MS = 20;
constexpr float SERVO_STEP_DEGREES = 6.0f;
constexpr uint16_t DISTANCE_PERIOD_MS = 100;
constexpr uint16_t SERVO_CENTER_HOLD_MS = 1000;
constexpr float SERVO_NEAR_CM = 40.0f, SERVO_FAR_CM = 60.0f;
constexpr uint16_t DISTANCE_LOST_GRACE_MS = 500;
constexpr uint16_t SERVO_US_MIN = 1000, SERVO_US_MAX = 2000;
constexpr uint8_t POT_PINS[3] = {34, 35, 36};
constexpr uint8_t LDR_PIN = 39;
constexpr uint8_t TRIG_PIN = 27, ECHO_PIN = 26;  // ECHO apres diviseur 1k/2k
constexpr uint8_t PIEZO_PIN = 25, PIEZO_CHANNEL = 8; // autre groupe LEDC
constexpr uint16_t INTENSITY_DEADZONE_ADC = 100;
constexpr uint16_t PIEZO_DEADZONE_ADC = 100; // potentiometre au minimum : silence
constexpr uint8_t SDA_PIN = 21, SCL_PIN = 22;
// Bouton BOOT / IO0 deja present sur la WROVER ; aucun fil a ajouter.
// GPIO4/32/33 sont libres depuis le retrait de l'encodeur.
constexpr uint8_t MODE_BUTTON_PIN = 0;
constexpr uint16_t BUTTON_DEBOUNCE_MS = 35;
constexpr uint16_t BUTTON_LONG_MS = 1200;
constexpr uint8_t UART_RX = 19, UART_TX = 23;  // jamais GPIO16/17 (PSRAM)
constexpr uint32_t USB_BAUD = 115200, UART_BAUD = 115200;
constexpr uint32_t IA_TIMEOUT_MS = 2000;
constexpr uint16_t IA_MIN_CONFIDENCE = 600;

// Demarrage autonome en REPOS : entrees pretes, moteurs et son coupes.
// BOOT selectionne DEMO, INTERACTIF puis REPOS ; aucun encodeur requis.
constexpr bool START_POTS = true;
constexpr bool START_LDR = true;
constexpr bool START_DISTANCE = true;
constexpr bool START_OLED = true;
constexpr bool START_BUTTON = true;
constexpr bool START_UART = true;
// Les moteurs et le piezo ne sont JAMAIS actives au demarrage.
constexpr uint16_t FRAME_MS = 40;
}
static_assert(Config::PIXEL_COUNT <= 300, "Verifier la quantite physique de LED");
static_assert(Config::SERVO_CENTER >= Config::SERVO_EXCURSION &&
              Config::SERVO_CENTER - Config::SERVO_EXCURSION >= Config::SERVO_MIN &&
              Config::SERVO_CENTER + Config::SERVO_EXCURSION <= Config::SERVO_MAX &&
              Config::SERVO_MAX <= 180, "Course servo incoherente");
static_assert(Config::SERVO_NEAR_CM > 0 && Config::SERVO_FAR_CM > Config::SERVO_NEAR_CM,
              "Distances de proximite incoherentes");
static_assert(Config::PIEZO_DEADZONE_ADC < 4094, "Zone muette piezo trop grande");

static_assert(Config::SERVO_UPDATE_MS > 0 && Config::SERVO_STEP_DEGREES > 0 &&
              Config::SERVO_STEP_DEGREES <= Config::SERVO_EXCURSION, "Rampe servo invalide");
