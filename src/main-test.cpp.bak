// Tijdelijke LDO2 test v2 - FeatherS3D
// Doel: LDO2 aan/uit schakelen en tegelijk de RGB LED aansturen.
// De RGB LED wordt ook uit LDO2 gevoed. Gaat hij branden in de AAN-fase,
// dan is LDO2 er echt. Blijft hij uit en blijft LDO2 3V3 op 0,14V,
// dan komt er echt niets uit LDO2.
//
// Gebruik als src/main.cpp, Serial Monitor 115200.
// Testopstelling: Feather LOS, uit het breadboard, alleen USB-C aangesloten.
// Niets anders aan de Feather: geen sensoren, geen jumpers, geen converter.

#include <Arduino.h>

#define LDO2_PWR_EN_PIN 39  // IO39 LDO2 PWR EN
#define BLUE_LED_PIN    13  // IO13 blauwe LED
#define RGB_LED_PIN     40  // IO40 RGB LED data, voeding via LDO2
#define VBUS_DETECT_PIN 34  // IO34 detect 5V present

void setup() {
  Serial.begin(115200);
  delay(2000);
  pinMode(BLUE_LED_PIN, OUTPUT);
  pinMode(VBUS_DETECT_PIN, INPUT);
  pinMode(LDO2_PWR_EN_PIN, OUTPUT);
  Serial.println();
  Serial.println("=== LDO2 TEST v2 ===");
  Serial.println("5 sec AAN, 5 sec UIT, herhalen. Meet LDO2 3V3 in beide fases.");
}

void loop() {
  // Fase AAN
  digitalWrite(LDO2_PWR_EN_PIN, HIGH);
  digitalWrite(BLUE_LED_PIN, HIGH);
  neopixelWrite(RGB_LED_PIN, 255, 0, 0);  // RGB rood, alleen als LDO2 voeding geeft
  Serial.printf("[AAN] IO39=%d VBUS-detect IO34=%d  -> LDO2 3V3 moet nu 3,3V zijn, RGB moet rood branden\n",
                digitalRead(LDO2_PWR_EN_PIN), digitalRead(VBUS_DETECT_PIN));
  delay(5000);

  // Fase UIT
  digitalWrite(LDO2_PWR_EN_PIN, LOW);
  digitalWrite(BLUE_LED_PIN, LOW);
  neopixelWrite(RGB_LED_PIN, 0, 0, 0);
  Serial.printf("[UIT] IO39=%d VBUS-detect IO34=%d  -> LDO2 3V3 moet nu ongeveer 0V zijn, RGB uit\n",
                digitalRead(LDO2_PWR_EN_PIN), digitalRead(VBUS_DETECT_PIN));
  delay(5000);
}
