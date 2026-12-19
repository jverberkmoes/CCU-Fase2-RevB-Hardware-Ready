// Project : Climate_Control_Welding_Filler_Materials_Fase_2
// Author  : Jos Verberkmoes
// Created : 11 Decmeber 2026
// Updated : 19 December 2026
// File    : include/config.h
// Purpose : Alle vaste instellingen op 1 plek
// Let op  : Vul je eigen WiFi / web-login hieronder in, deel dit
//             bestand nooit met wachtwoorden erin.

#pragma once

// ===========================
// Pinout - volgens je schema CCU-Fase-2
// ===========================
#define FAN_PIN        11  // GPIO11 -> direct naar PWM van Fan-1 + Fan-2
#define HEATER_PIN     10  // GPIO10 -> DFR0457 Gravity MOSFET -> Heatpad
#define BUZZER_PIN     12  // Pas aan als je buzzer op een andere pin zit

#define FAN1_TACH_PIN  33  // Tacho Fan-1, externe 10k pull-up naar 3.3V
#define FAN2_TACH_PIN  38  // Tacho Fan-2, externe 10k pull-up naar 3.3V

// I2C bussen voor 2x SHT45, allebei op adres 0x44
// LET OP naamgeving FeatherS3D (pinout-kaart), dit was de verwarring:
//   Board I2C1 = onderste Stemma QT, SDA=IO8,  SCL=IO9,  voeding = hoofd-LDO 3V3 (altijd aan)
//                Hier zit ook de MAX17048 fuel gauge op, adres 0x36. Dat is normaal!
//   Board I2C2 = bovenste Stemma QT, SDA=IO16, SCL=IO15, voeding = LDO2 3V3
//                LET OP: hier zaten SDA/SCL omgedraaid in v1.3/v1.4!
//                Pinout-kaart, van boven naar beneden:
//                  I2C1: SCL,  SDA,  3V3, GND   (SCL=IO9,  SDA=IO8)
//                  I2C2: IO15, IO16, 3V3, GND   (dus IO15=SDA, IO16=SCL)
//                LDO2 staat UIT bij boot en moet eerst aan via IO39, anders krijgt
//                sensor 2 geen voeding (alleen parasitaire voeding via SDA/SCL).
// In de code: I2CBus0 = board I2C1 = sensor 1, I2CBus1 = board I2C2 = sensor 2.
#define I2C1_SDA  8
#define I2C1_SCL  9
#define I2C2_SDA  16
#define I2C2_SCL  15
#define LDO2_PWR_EN_PIN 39  // IO39 = LDO2 Power Enable, HIGH = LDO2 3V3 aan (I2C2 + RGB LED)
#define SHT45_I2C_ADDR_44  0x44

// Nextion display - Serial1 of Serial2, pas aan naar je bedrading
#define NEXTION_RX  17
#define NEXTION_TX  18

// ===========================
// PWM - HIER ZAT JE PROBLEEM
// ===========================
// Fan: P12 Pro wil 25 kHz, direct drive, niet via 2N2222A
#define LEDC_FREQ_FAN     25000
#define LEDC_BITS_FAN     10      // 0..1023 - 12-bit @ 25kHz kan NIET op ESP32-S3 (max 19,5kHz)
#define FAN_ACTIVE_LOW    0       // 0 = direct, 1 = via inverterende transistor

// Heater: weerstand, 100 Hz is meer dan genoeg voor DFR0457
// DFR0457 is traag door zijn optocoupler, 25 kHz vervormt je signaal
#define LEDC_FREQ_HEATER  100
#define LEDC_BITS_HEATER  12
#define HEATER_ACTIVE_LOW 0       // DFR0457: HIGH = AAN

// ===========================
// Fan - Arctic P12 Pro
// ===========================
#define FAN_PULSES_PER_REV   2
#define FAN_MIN_PCT          12   // Onder ~12% valt hij stil, P12 Pro: 0 RPM onder 5%
#define FAN_KICK_THRESH_PCT  12   // Ook baseline 15% krijgt kick, anders start P12 Pro niet
#define FAN_KICK_MS          500  // 0,5 sec op 100%
#define FAN_BASELINE         15   // Rustige circulatie, was 30% = veel lawaai
#define FAN_MAX_PCT          100
#define FAN_SAFE_PCT_ON_TSFAIL  60
#define FAN_MIN_PCT_ON_RHFAIL   20

// Tacho: periode-meting. 600 RPM = 50ms, 3000 RPM = 10ms
// Filter: negeer pulsen korter dan 4ms (storing) of langer dan 90ms
#define TACH_MIN_US  4000
#define TACH_MAX_US  90000

// ===========================
// Regeling
// ===========================
#define KP_HEAT        8.0f   // % PWM per graad fout
#define HEAT_DEADBAND_C 0.3f  // Binnen 0,3C niks doen, voorkomt jojo-en

#define KP_FAN_HUM     3.0f   // % fan per % RV boven setpoint
#define KP_FAN_TEMP    10.0f  // % fan per graad boven setpoint
#define FAN_OVERSHOOT_DEADBAND_C 1.0f
#define HUMID_HYSTERESIS 2.0f // Binnen 2% RV boven setpoint niks doen

#define TEMP_FAIL_THRESHOLD_C  60.0f // Boven 60C: heater uit, fans vol, latch
#define TEMP_SETPOINT_DEFAULT  28.0f // Voor lasdraad: warm + droog
#define HUM_SETPOINT_DEFAULT   35.0f // Voor lasdraad: liever 30-40% dan 50%

// ===========================
// Heater limieten
// ===========================
#define MAX_HEATER_PCT_SOFT  70  // Max 70% via website / regeling
#define HEATER_SOFTSTART_MS  5000 // In 5 sec langzaam opbouwen

// ===========================
// WiFi / Web / Files
// ===========================
#define HTTP_PORT 80
#define MDNS_NAME "climatecontrol"
#define HISTORY_FILE "/history.csv"
#define HISTORY_INTERVAL_MS (4UL * 3600UL * 1000UL) // Elke 4 uur loggen

// VUL HIER JE EIGEN GEGEVENS IN - NIET DELEN
#define DEFAULT_WIFI_SSID  "Distrian"
#define DEFAULT_WIFI_PASS  "QKNKEKJD"
#define DEFAULT_AP_SSID    "ClimateControl-AP"
#define DEFAULT_AP_PASS    "wfmaterials"
#define DEFAULT_HTTP_USER  "admin"
#define DEFAULT_HTTP_PASS  "climate"

#define AUTH_USE_NVS 1
#define FORCE_NVS_ERASE_ON_BOOT 0