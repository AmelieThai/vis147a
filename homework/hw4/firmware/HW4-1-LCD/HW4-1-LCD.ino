#include <LiquidCrystal.h>

// VIS 147A - HW4 - Premier tutoriel : LCD1602 a 16 broches.
// LCD RS (4) -> D7 ; E (6) -> D8.
// LCD DB4 (11) -> D9 ; DB5 (12) -> D10 ; DB6 (13) -> D11 ; DB7 (14) -> D12.
// LCD VSS (1) et RW (5) -> GND ; VDD (2) -> 5V.
// LCD VO (3) -> patte centrale du potentiometre 10 kohms.
// Pattes exterieures du potentiometre -> 5V et GND.
// LCD A (15) -> 5V via 220 ohms ; K (16) -> GND.
// LCD DB0 a DB3 (7 a 10) : sans connexion.
LiquidCrystal lcd(7, 8, 9, 10, 11, 12);

void setup() {
  Serial.begin(9600);
  lcd.begin(16, 2);
  lcd.setCursor(0, 0);
  lcd.print("Hello, world!");
  Serial.println(F("HW4 - LCD initialise. Regler le contraste si le texte est invisible."));
}

void loop() {
  unsigned long seconds = millis() / 1000UL;
  lcd.setCursor(0, 1);
  lcd.print("Temps: ");
  lcd.print(seconds);
  lcd.print(" s");
  Serial.print(F("Temps: "));
  Serial.print(seconds);
  Serial.println(F(" s"));
  delay(1000);
}
