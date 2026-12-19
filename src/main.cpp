// Project : Climate_Control_Welding_Filler_Materials_Fase_2
// Author  : Jos Verberkmoes
// Created : 11 Decmeber 2026
// Updated : 19 December 2026
// File    : src/main.cpp - OPTIE 1, volledige versie
// Doel    : Klimaatkast voor lasdraad - temp + RV regelen
// Opbouw  : Laag 1 = fan/heater PWM (snel)
//           Laag 2 = klimaat-regeling (traag, elke 5 sec)
//           Laag 3 = website + Nextion (alleen tonen / setpoints)
// Fixes   : 1) Fan 25kHz / Heater 100Hz gesplitst
//              initPwm() gebruikt nu LEDC_FREQ_FAN en LEDC_FREQ_HEATER, niet meer één LEDC_FREQ voor allebei
//              Heater blijft op DFR0457, HEATER_ACTIVE_LOW = 0.
//           2) Fan direct drive, geen 2N2222A meer
//              FAN_ACTIVE_LOW = 0, geen omkering meer via 2N2222A.
//           3) RPM via periode-meting + mediaan
//              geen 1-seconde tellen meer. Je krijgt nu elke puls een RPM, met mediaan-filter over 5 metingen. 
//              Resolutie bij 600 RPM is nu ∼5 RPM in plaats van 30 RPM.
//           4. computePwmCommands() + applyFailsafes() worden nu écht aangeroepen in loop(), 
//              elke 5 seconden. En applyFailsafes() draait altijd, ook in test-override. 
//              Override mag je regeling overrulen, nooit je beveiliging. 
//              Failsafe werkt altijd, ook in test-override 
//           6) applyOutputs() alleen bij verandering
//              Geen Serial-spam meer elke loop.

#include <Arduino.h>
#include <SensirionI2cSht4x.h>
#include <Preferences.h>
#include <config.h>
#include <LittleFS.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <nvs_flash.h>
#include <algorithm>
#include <time.h>
#include <nextion.h>

#define NO_GLOBAL_INSTANCES
#include <Wire.h>
#include <deque>

#ifndef HTTP_PROTECT_RESET
#define HTTP_PROTECT_RESET 1
#endif

#ifdef MDNS_NAME
#undef MDNS_NAME
#endif

bool mdnsActive = false;
const char* MDNS_NAME = "climatecontrol";
// ===========================
// Objecten
// ===========================
TwoWire I2CBus0 = TwoWire(0);
TwoWire I2CBus1 = TwoWire(1);
SensirionI2cSht4x sht45_1;
SensirionI2cSht4x sht45_2;
WebServer server(HTTP_PORT);

// ===========================
// Logging
// ===========================
std::deque<String> logBuffer;
const size_t LOG_MAX_LINES = 200;
static inline void appendLog(const String& line) {
  logBuffer.push_back(line);
  if (logBuffer.size() > LOG_MAX_LINES) logBuffer.pop_front();
  Serial.println(line);
}

// ===========================
// State
// ===========================
enum Fault : uint32_t {
  FAULT_NONE = 0,
  FAULT_OVERHEAT = 1 << 0,
  FAULT_TEMP_SENSOR = 1 << 1,
  FAULT_RH_SENSOR = 1 << 2,
  FAULT_PWM_STALL = 1 << 3,
};

struct RegulationState {
  float tempSetpoint = TEMP_SETPOINT_DEFAULT;
  float humSetpoint = HUM_SETPOINT_DEFAULT;
  float currentTemp = NAN;
  float currentHum = NAN;
  float sensor1Temp = NAN;
  float sensor1Hum = NAN;
  float sensor2Temp = NAN;
  float sensor2Hum = NAN;
  bool heaterOn = false;
  bool fanOn = false;
} state;

struct SystemState {
  uint32_t faults = FAULT_NONE;
  bool faultLatched = false;
  uint8_t fanCmdPct = 0;
  uint8_t heaterCmdPct = 0;
  uint32_t lastPwmUpdateMs = 0;
  uint8_t heaterAppliedPct = 0;
} S;

uint8_t g_heaterSoftLimitPct = MAX_HEATER_PCT_SOFT;
bool g_testOverride = false;
static uint32_t g_overrideStartMs = 0;

// Heater soft-limit helpers
uint8_t getHeaterLimit() { return g_heaterSoftLimitPct; }
void setHeaterLimit(uint8_t lim) { g_heaterSoftLimitPct = constrain(lim, 0, 100); }

// ===========================
// Fan RPM - periode-meting (FIX 3)
// ===========================
volatile uint32_t g_fan1PulseCount = 0;
volatile uint32_t g_fan2PulseCount = 0;
volatile uint32_t g_fan1LastUs = 0;
volatile uint32_t g_fan1PeriodUs = 0;
volatile bool g_fan1New = false;
volatile uint32_t g_fan2LastUs = 0;
volatile uint32_t g_fan2PeriodUs = 0;
volatile bool g_fan2New = false;
uint16_t g_fan1Rpm = 0;
uint16_t g_fan2Rpm = 0;
float g_fan1Buf[5] = {0,0,0,0,0};
float g_fan2Buf[5] = {0,0,0,0,0};
uint8_t g_fanBufIdx = 0;
uint32_t g_lastRpmCalcMs = 0;
// FIX 13-12 diagnose: laatste meet-fout per sensor (0 = ok)
volatile int g_sht1Err = -1;
volatile int g_sht2Err = -1;
static uint32_t g_lastStallKickMs = 0;

static float median5(float *b) {
  float s[5]; memcpy(s, b, sizeof(s));
  for (int i=0;i<5;i++) for (int j=i+1;j<5;j++) if (s[j]<s[i]) { float t=s[i]; s[i]=s[j]; s[j]=t; }
  return s[2];
}

void IRAM_ATTR fan1TachIsr() {
  g_fan1PulseCount++;
  uint32_t now = micros();
  uint32_t p = now - g_fan1LastUs;
  if (p >= TACH_MIN_US && p <= TACH_MAX_US) { g_fan1PeriodUs = p; g_fan1New = true; }
  g_fan1LastUs = now;
}
void IRAM_ATTR fan2TachIsr() {
  g_fan2PulseCount++;
  uint32_t now = micros();
  uint32_t p = now - g_fan2LastUs;
  if (p >= TACH_MIN_US && p <= TACH_MAX_US) { g_fan2PeriodUs = p; g_fan2New = true; }
  g_fan2LastUs = now;
}

void computeFanRpms() {
  if (g_fan1New) {
    g_fan1New = false;
    uint32_t p; noInterrupts(); p = g_fan1PeriodUs; interrupts();
    float rpm = 60000000.0f / (static_cast<float>(p) * static_cast<float>(FAN_PULSES_PER_REV));
    g_fan1Buf[g_fanBufIdx] = rpm;
    g_fan1Rpm = (uint16_t)median5(g_fan1Buf);
  }
  if (g_fan2New) {
    g_fan2New = false;
    uint32_t p; noInterrupts(); p = g_fan2PeriodUs; interrupts();
    float rpm = 60000000.0f / (static_cast<float>(p) * static_cast<float>(FAN_PULSES_PER_REV));
    g_fan2Buf[g_fanBufIdx] = rpm;
    g_fan2Rpm = (uint16_t)median5(g_fan2Buf);
  }
  g_fanBufIdx = static_cast<uint8_t>((static_cast<unsigned int>(g_fanBufIdx) + 1U) % 5U);
  if (micros() - g_fan1LastUs > 300000) g_fan1Rpm = 0;
  if (micros() - g_fan2LastUs > 300000) g_fan2Rpm = 0;
}

// ===========================
// PWM (FIX 1 + 2)
// ===========================
inline uint32_t pctToDutyFan(uint8_t pct) {
  uint32_t m = (1u << LEDC_BITS_FAN) - 1;
  return (static_cast<uint32_t>(pct) * m + 50U) / 100U;
}
inline uint32_t pctToDutyHeater(uint8_t pct) {
  uint32_t m = (1u << LEDC_BITS_HEATER) - 1;
  return (static_cast<uint32_t>(pct) * m + 50U) / 100U;
}

void initPwm() {
  // FIX 1: 2 verschillende frequenties!
  // FIX 13-12: ledcAttach() geeft bool terug. Bij 12-bit @ 25kHz faalde dit stil.
  // Nu 10-bit in config.h, dit moet true zijn. Check Serial Monitor!
  bool fanOk = ledcAttach(FAN_PIN, LEDC_FREQ_FAN, LEDC_BITS_FAN);
  bool heatOk = ledcAttach(HEATER_PIN, LEDC_FREQ_HEATER, LEDC_BITS_HEATER);
  Serial.printf("[PWM] Fan attach=%d (GPIO%d %dHz %d-bit) Heater attach=%d\n",
    fanOk ? 1 : 0, FAN_PIN, LEDC_FREQ_FAN, LEDC_BITS_FAN, heatOk ? 1 : 0);
  if (!fanOk) appendLog("[ERROR] LEDC fan attach FAILED - fans krijgen geen PWM!");
  ledcWrite(FAN_PIN, 0);
  ledcWrite(HEATER_PIN, 0);
}
void restartPwmDriver() {
  ledcDetach(FAN_PIN); ledcDetach(HEATER_PIN);
  delay(10); initPwm();
}

// Fan kick + heater soft-start + apply (FIX 5)
static uint8_t g_fanAppliedPct = 0;
static uint32_t g_fanKickUntilMs = 0;
static uint8_t g_heaterRampPct = 0;
static uint32_t g_heaterRampLastMs = 0;

void applyOutputs() {
  static uint8_t lastFan = 255, lastHeater = 255;
  static uint32_t lastWriteMs = 0;
  uint32_t nowMs = millis();

  uint8_t heaterTarget = S.heaterCmdPct;
  if (heaterTarget > g_heaterSoftLimitPct) heaterTarget = g_heaterSoftLimitPct;

  if (heaterTarget > g_heaterRampPct) {
    uint32_t dt = nowMs - g_heaterRampLastMs;
    if (dt > 50) {
      uint8_t step = (uint8_t)(dt * 100 / HEATER_SOFTSTART_MS) + 1;
      g_heaterRampPct = min<uint8_t>(heaterTarget, g_heaterRampPct + step);
      g_heaterRampLastMs = nowMs;
    }
  } else { g_heaterRampPct = heaterTarget; g_heaterRampLastMs = nowMs; }

  uint8_t fanTarget = S.fanCmdPct;
  // Kick 1: opstarten vanuit 0 (nu ook bij baseline 15%, thresh=12 in config.h)
  if (g_fanAppliedPct == 0 && fanTarget >= FAN_KICK_THRESH_PCT && FAN_KICK_MS > 0)
    g_fanKickUntilMs = nowMs + FAN_KICK_MS;
  // Kick 2 VERWIJDERD 13-12 Jos: dit veroorzaakte het jojo-en op 50%.
  // Reden: Fan2 tacho geeft altijd 0 (geen pulsen), dus de code dacht steeds
  // "fans staan stil" en gaf elke 5 sec een 100% kick. Ook met 1 fan alleen.
  // Alleen Kick 1 (opstart vanuit 0) blijft. Een kapotte tacho mag nooit
  // de PWM gaan sturen. Tacho is alleen meten, geen regelen.
  (void)g_lastStallKickMs;
  uint8_t fanOut = (nowMs < g_fanKickUntilMs) ? 100 : fanTarget;
  if (fanOut > 0 && fanOut < FAN_MIN_PCT) fanOut = FAN_MIN_PCT;
  g_fanAppliedPct = fanOut;

  if (fanOut == lastFan && g_heaterRampPct == lastHeater && nowMs - lastWriteMs < 100) return;

  uint32_t fanDuty = pctToDutyFan(fanOut);
  uint32_t heaterDuty = pctToDutyHeater(g_heaterRampPct);
  #if FAN_ACTIVE_LOW
    fanDuty = ((1u << LEDC_BITS_FAN) - 1) - fanDuty;
  #endif
  #if HEATER_ACTIVE_LOW
    heaterDuty = ((1u << LEDC_BITS_HEATER) - 1) - heaterDuty;
  #endif
  ledcWrite(FAN_PIN, fanDuty);
  ledcWrite(HEATER_PIN, heaterDuty);
  S.heaterAppliedPct = g_heaterRampPct;
  S.lastPwmUpdateMs = nowMs;
  lastFan = fanOut; lastHeater = g_heaterRampPct; lastWriteMs = nowMs;
}

void pwmWatchdog() {
  if (millis() - S.lastPwmUpdateMs > 2000) {
    S.faults |= FAULT_PWM_STALL;
    restartPwmDriver();
    S.lastPwmUpdateMs = millis();
  } else S.faults &= ~FAULT_PWM_STALL;
}

// ===========================
// Regeling (FIX 4)
// ===========================
void computePwmCommands() {
  float e_heat = state.tempSetpoint - state.currentTemp - HEAT_DEADBAND_C;
  if (e_heat <= 0) { S.heaterCmdPct = 0; state.heaterOn = false; }
  else {
    float u = KP_HEAT * e_heat;
    S.heaterCmdPct = (uint8_t)constrain(u, 0, 100);
    state.heaterOn = (S.heaterCmdPct > 0);
  }
  // FIX: nu met echte humSetpoint, niet meer hardcoded 50%
  float e_hum = state.currentHum - state.humSetpoint - HUMID_HYSTERESIS;
  float hum_u = (e_hum > 0) ? KP_FAN_HUM * e_hum : 0;
  float e_over = state.currentTemp - (state.tempSetpoint + FAN_OVERSHOOT_DEADBAND_C);
  float temp_u = (e_over > 0) ? KP_FAN_TEMP * e_over : 0;
  float fanPct = max<float>(FAN_BASELINE, max(hum_u, temp_u));
  S.fanCmdPct = (uint8_t)constrain(fanPct, 0, 100);
  state.fanOn = (S.fanCmdPct > 0);
}

void applyFailsafes() {
  bool tempValid = isfinite(state.currentTemp) && state.currentTemp > -40 && state.currentTemp < 125;
  bool rhValid = isfinite(state.currentHum) && state.currentHum >= 0 && state.currentHum <= 100;
  if (tempValid) S.faults &= ~FAULT_TEMP_SENSOR; else S.faults |= FAULT_TEMP_SENSOR;
  if (rhValid) S.faults &= ~FAULT_RH_SENSOR; else S.faults |= FAULT_RH_SENSOR;
  if (tempValid && state.currentTemp > TEMP_FAIL_THRESHOLD_C) {
    S.faults |= FAULT_OVERHEAT; S.faultLatched = true;
  }
  if ((S.faults & FAULT_OVERHEAT) || S.faultLatched) {
    S.heaterCmdPct = 0; S.fanCmdPct = FAN_MAX_PCT;
  }
  if ((S.faults & FAULT_TEMP_SENSOR) && !(S.faults & FAULT_OVERHEAT)) {
    S.heaterCmdPct = 0;
    S.fanCmdPct = max<uint8_t>(S.fanCmdPct, FAN_SAFE_PCT_ON_TSFAIL);
  }
  if (S.faults & FAULT_RH_SENSOR)
    S.fanCmdPct = max<uint8_t>(S.fanCmdPct, FAN_MIN_PCT_ON_RHFAIL);
}

bool tryClearLatch() {
  if (isfinite(state.currentTemp) && state.currentTemp < (TEMP_FAIL_THRESHOLD_C - 5.0f)) {
    S.faultLatched = false; S.faults &= ~FAULT_OVERHEAT; return true;
  }
  return false;
}

void updateBuzzer() {
  static bool st = false; static uint32_t lastToggle = 0;
  if (S.faults != FAULT_NONE) {
    if (millis() - lastToggle > 500) { st = !st; digitalWrite(BUZZER_PIN, st); lastToggle = millis(); }
  } else digitalWrite(BUZZER_PIN, LOW);
}

// ===========================
// NVS helpers
// ===========================
Preferences prefs;
uint8_t loadHeaterSoftLimitFromNvs(bool &ok) {
  Preferences p; p.begin("heater", false);
  uint8_t v = p.getUChar("softlim", 255); p.end();
  ok = (v != 255); return ok ? v : MAX_HEATER_PCT_SOFT;
}
void saveHeaterSoftLimitToNvs(uint8_t v) {
  Preferences p; p.begin("heater", false); p.putUChar("softlim", v); p.end();
}
struct WifiCreds { String ssid; String pass; bool have; };
WifiCreds loadWifiCreds() {
  prefs.begin("wifi", true);
  bool hasSsid = prefs.isKey("ssid"); bool hasPass = prefs.isKey("pass");
  WifiCreds c; c.ssid = hasSsid ? prefs.getString("ssid","") : "";
  c.pass = hasPass ? prefs.getString("pass","") : ""; prefs.end();
  c.have = hasSsid && hasPass && c.ssid.length()>0 && c.pass.length()>0; return c;
}
bool saveWifiCreds(const String& ssid, const String& pass) {
  prefs.begin("wifi", false); prefs.putString("ssid", ssid); prefs.putString("pass", pass); prefs.end(); return true;
}
struct AuthCreds { String user; String pass; bool have; };
AuthCreds loadAuthCreds() {
  Preferences p; p.begin("auth", false);
  bool hu = p.isKey("user"); bool hp = p.isKey("pass");
  AuthCreds c; c.user = hu ? p.getString("user","") : ""; c.pass = hp ? p.getString("pass","") : ""; p.end();
  c.have = hu && hp && c.user.length()>0 && c.pass.length()>0; return c;
}
bool saveAuthCreds(const String& user, const String& pass) {
  Preferences p; p.begin("auth", false); p.putString("user", user); p.putString("pass", pass); p.end(); return true;
}
bool seedAuthIfEmpty() {
  AuthCreds c = loadAuthCreds();
  if (!c.have) return saveAuthCreds(DEFAULT_HTTP_USER, DEFAULT_HTTP_PASS);
  return false;
}
bool authenticateRequest() {
  AuthCreds c = loadAuthCreds();
  return server.authenticate(c.user.c_str(), c.pass.c_str());
}
String getContentType(const String& path) {
  if (path.endsWith(".html")) return F("text/html");
  if (path.endsWith(".css")) return F("text/css");
  if (path.endsWith(".js")) return F("application/javascript");
  if (path.endsWith(".json")) return F("application/json");
  if (path.endsWith(".png")) return F("image/png");
  if (path.endsWith(".jpg") || path.endsWith(".jpeg")) return F("image/jpeg");
  if (path.endsWith(".svg")) return F("image/svg+xml");
  if (path.endsWith(".ico")) return F("image/x-icon");
  return F("text/plain");
}
String getTimestamp() {
  struct tm ti; char buf[32];
  if (getLocalTime(&ti, 1000)) strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &ti);
  else snprintf(buf, sizeof(buf), "%lu", (unsigned long)millis());
  return String(buf);
}

// ===========================
// Web handlers - volledig overgenomen uit je oude versie
// ===========================
void handleWifiStatus() {
  WifiCreds c = loadWifiCreds(); JsonDocument doc;
  doc["ssid"] = c.ssid; doc["have"] = c.have;
  String out; serializeJson(doc, out); server.send(200, "application/json", out);
}
void handleStatus() {
  JsonDocument doc;
  doc["temp_C"] = state.currentTemp;
  doc["rh_pct"] = state.currentHum;
  doc["setpoint_C"] = state.tempSetpoint;
  doc["hum_setpoint_pct"] = state.humSetpoint;
  doc["fan_pct"] = S.fanCmdPct;
  doc["fan_applied_pct"] = (int)g_fanAppliedPct; // FIX 13-12: wat echt op GPIO11 staat (100% tijdens kick)
  doc["sensor1_err"] = (int)g_sht1Err;
  doc["sensor2_err"] = (int)g_sht2Err;
  doc["fan1_tach_pulses"] = (int)g_fan1PulseCount; // FIX 13-12: loopt dit op? Zo niet, geen tacho-pulsen
  doc["fan2_tach_pulses"] = (int)g_fan2PulseCount;
  doc["fan2_pct"] = S.fanCmdPct; // Fase 2: 1 PWM-signaal (GPIO11) stuurt beide fans gelijk aan
  doc["sensor1_temp_C"] = state.sensor1Temp;
  doc["sensor1_rh_pct"] = state.sensor1Hum;
  doc["sensor2_temp_C"] = state.sensor2Temp;
  doc["sensor2_rh_pct"] = state.sensor2Hum;
  doc["heater_pct"] = S.heaterCmdPct;
  doc["faults_hex"] = String("0x") + String(S.faults, HEX);
  doc["latched"] = S.faultLatched;
  doc["heater_limit_pct"] = (int)g_heaterSoftLimitPct;
  doc["heater_applied_pct"] = (int)S.heaterAppliedPct;
  doc["fan_rpm"] = (int)g_fan1Rpm;
  doc["fan2_rpm"] = (int)g_fan2Rpm;
  doc["setpoint_source"] = "web";
  bool sta = (WiFi.getMode() == WIFI_STA && WiFi.status() == WL_CONNECTED);
  doc["wifi_mode"] = sta ? "STA" : "AP";
  IPAddress ip = sta ? WiFi.localIP() : WiFi.softAPIP();
  doc["ip"] = ip.toString();
  String out; serializeJson(doc, out); server.send(200, "application/json", out);
}
void handleRoot() {
  File f = LittleFS.open("/index.html", "r");
  if (!f) { server.send(404, "text/plain", "index.html not found"); return; }
  server.streamFile(f, F("text/html")); f.close();
}
void handleGuide() {
  File f = LittleFS.open("/guide.html", "r");
  if (!f) { server.send(404, "text/plain", "guide.html not found"); return; }
  server.streamFile(f, F("text/html")); f.close();
}
void handleSettings() {
  if (!authenticateRequest()) { server.requestAuthentication(); return; }
  if (!server.hasArg("plain")) { server.send(400, "application/json", "{\"error\":\"no body\"}"); return; }
  JsonDocument doc; auto err = deserializeJson(doc, server.arg("plain"));
  if (err) { server.send(400, "application/json", "{\"error\":\"bad json\"}"); return; }
  String ssid = doc["ssid"] | ""; String pass = doc["pass"] | "";
  if (ssid.isEmpty() || pass.isEmpty()) { server.send(400, "application/json", "{\"error\":\"ssid/pass required\"}"); return; }
  saveWifiCreds(ssid, pass);
  appendLog(String("[SET] WiFi SSID -> ") + ssid);
  JsonDocument resp; resp["ok"] = true; resp["ssid"] = ssid;
  String out; serializeJson(resp, out); server.send(200, "application/json", out);
  delay(500); ESP.restart();
}
void handleAlarmReset() {
  if (HTTP_PROTECT_RESET && !authenticateRequest()) { server.requestAuthentication(); return; }
  bool ok = tryClearLatch();
  JsonDocument doc; doc["ok"] = ok; doc["latched"] = S.faultLatched;
  String out; serializeJson(doc, out); server.send(ok ? 200 : 409, "application/json", out);
}
void handleSettingsAuthPage() {
  if (!authenticateRequest()) { server.requestAuthentication(); return; }
  File f = LittleFS.open("/settings-auth.html", "r");
  if (!f) { server.send(404, "text/plain", "settings-auth.html not found"); return; }
  server.streamFile(f, F("text/html")); f.close();
}
void handleSettingsAuthPost() {
  if (!authenticateRequest()) { server.requestAuthentication(); return; }
  if (!server.hasArg("plain")) { server.send(400, "application/json", "{\"error\":\"no body\"}"); return; }
  JsonDocument doc; auto err = deserializeJson(doc, server.arg("plain"));
  if (err) { server.send(400, "application/json", "{\"error\":\"bad json\"}"); return; }
  String user = doc["user"] | ""; String pass = doc["pass"] | "";
  if (user.isEmpty() || pass.isEmpty()) { server.send(400, "application/json", "{\"error\":\"user/pass required\"}"); return; }
  saveAuthCreds(user, pass);
  JsonDocument resp; resp["ok"] = true; resp["user"] = user;
  String out; serializeJson(resp, out); server.send(200, "application/json", out);
}
void handleLog() {
  String out; size_t bytes = 0;
  for (auto &line : logBuffer) {
    if (bytes + line.length() + 1 > 4096) break;
    out += line; out += '\n'; bytes = out.length();
  }
  server.send(200, "text/plain", out);
}
void handleHeaterPage() {
  JsonDocument doc; doc["limit_pct"] = (int)g_heaterSoftLimitPct;
  String out; serializeJson(doc, out); server.send(200, "application/json", out);
}
void handleTestPwm() {
  if (server.hasArg("fan")) {
    int fanPct = server.arg("fan").toInt();
    S.fanCmdPct = static_cast<uint8_t>(fanPct < 0 ? 0 : (fanPct > 100 ? 100 : fanPct));
  }
  if (server.hasArg("heat")) {
    int heaterPct = server.arg("heat").toInt();
    S.heaterCmdPct = static_cast<uint8_t>(heaterPct < 0 ? 0 : (heaterPct > 100 ? 100 : heaterPct));
  }
  // FIX: override met auto-off na 30 sec, failsafe blijft actief
  g_testOverride = true; g_overrideStartMs = millis();
  applyOutputs();
  appendLog(String("[TEST] Override=ON Fan=") + S.fanCmdPct + "% Heat=" + S.heaterCmdPct + "%");
  JsonDocument doc; doc["ok"] = true; doc["fan_pct"] = S.fanCmdPct; doc["heater_pct"] = S.heaterCmdPct;
  String out; serializeJson(doc, out); server.send(200, "application/json", out);
}
void handleTestOverride() {
  bool enable = true;
  if (server.hasArg("enable")) enable = (server.arg("enable").toInt() != 0);
  g_testOverride = enable; g_overrideStartMs = millis();
  JsonDocument doc; doc["ok"] = true; doc["override"] = g_testOverride;
  String out; serializeJson(doc, out); server.send(200, "application/json", out);
}
void handleHeaterPost() {
  if (!authenticateRequest()) { server.requestAuthentication(); return; }
  if (!server.hasArg("plain")) { server.send(400, "application/json", "{\"error\":\"no body\"}"); return; }
  JsonDocument doc; auto err = deserializeJson(doc, server.arg("plain"));
  if (err) { server.send(400, "application/json", "{\"error\":\"bad json\"}"); return; }
  int v = doc["limit_pct"] | -1;
  if (v < 0 || v > 100) { server.send(400, "application/json", "{\"error\":\"0..100\"}"); return; }
  setHeaterLimit((uint8_t)v); saveHeaterSoftLimitToNvs(g_heaterSoftLimitPct);
  appendLog(String("[SET] Heater soft-limit -> ") + v + "%");
  JsonDocument resp; resp["ok"] = true; resp["limit_pct"] = (int)g_heaterSoftLimitPct;
  String out; serializeJson(resp, out); server.send(200, "application/json", out);
}
void handleSetpoints() {
  // NIEUW: website kan nu temp + hum setpoint zetten
  if (!server.hasArg("plain")) { server.send(400, "application/json", "{\"error\":\"no body\"}"); return; }
  JsonDocument doc; auto err = deserializeJson(doc, server.arg("plain"));
  if (err) { server.send(400, "application/json", "{\"error\":\"bad json\"}"); return; }
  if (doc["temp_C"].is<float>()) state.tempSetpoint = constrain(doc["temp_C"].as<float>(), 10.0f, 50.0f);
  if (doc["hum_pct"].is<float>()) state.humSetpoint = constrain(doc["hum_pct"].as<float>(), 20.0f, 70.0f);
  JsonDocument resp; resp["ok"] = true; resp["temp_C"] = state.tempSetpoint; resp["hum_pct"] = state.humSetpoint;
  String out; serializeJson(resp, out); server.send(200, "application/json", out);
}
void handleHistory() {
  File f = LittleFS.open(HISTORY_FILE, "r");
  if (!f) { server.send(404, "text/plain", "history.csv not found"); return; }
  server.sendHeader("Content-Disposition", "attachment; filename=history.csv");
  server.streamFile(f, "text/csv"); f.close();
}
void logInfoSnapshot() {
  char buf[160];
  // FIX 13-12: S1/S2 apart loggen + fan toegepast, anders is S2-storing onzichtbaar in /log
  snprintf(buf, sizeof(buf), "T=%.1fC RH=%.1f%% SP=%.1fC Fan=%u%%(toegepast %u%%) Heater=%u%% Faults=0x%08lX Latch=%d S1=%.1f/%.0f S2=%.1f/%.0f S2err=%d",
    state.currentTemp, state.currentHum, state.tempSetpoint, S.fanCmdPct, g_fanAppliedPct, S.heaterCmdPct,
    (unsigned long)S.faults, S.faultLatched,
    state.sensor1Temp, state.sensor1Hum, state.sensor2Temp, state.sensor2Hum, (int)g_sht2Err);
  appendLog(String("[INFO] ") + buf);
}
void appendHistoryRecord() {
  File f = LittleFS.open(HISTORY_FILE, FILE_APPEND);
  if (!f) { appendLog("[ERROR] Cannot open history.csv"); return; }
  bool sta = (WiFi.getMode() == WIFI_STA && WiFi.status() == WL_CONNECTED);
  String ts = getTimestamp();
  char line[256];
  snprintf(line, sizeof(line), "%lu;%s;%s;%.1f;%.1f;%.1f;%.1f;%u;%.1f;%lu\n",
    millis(), ts.c_str(), sta ? "STA" : "AP",
    state.currentTemp, state.currentHum, state.tempSetpoint,
    (float)S.fanCmdPct, g_fan1Rpm, (float)S.heaterCmdPct, (unsigned long)S.faults);
  String csvLine(line); csvLine.replace(".", ",");
  f.print(csvLine); f.close();
  appendLog("[INFO] 4-hour history record stored");
}
void initNtp() {
  configTzTime("CET-1CEST,M3.5.0/02,M10.5.0/03", "pool.ntp.org", "time.nist.gov");
  struct tm ti;
  if (getLocalTime(&ti, 10000)) appendLog("[INFO] NTP synchronized");
  else appendLog("[WARN] NTP synchronization failed");
}
void printPrePowerChecklist() {
  Serial.println(F("=== Pre-Power Checklist ==="));
  Serial.println(F("[INFO] ESD bescherming gebruikt?"));
  Serial.println(F("[INFO] Visuele inspectie: geen soldeerbruggen"));
  Serial.println(F("[INFO] Multimeter: GND-VCC geen kortsluiting"));
  Serial.println(F("[INFO] Thermische zekering in serie met heater aanwezig"));
  WifiCreds w = loadWifiCreds(); AuthCreds a = loadAuthCreds();
  Serial.printf("[CHECK] WiFi creds in NVS: %s\n", w.have ? "PASS" : "FAIL");
  Serial.printf("[CHECK] Auth creds in NVS: %s\n", a.have ? "PASS" : "FAIL");
  Serial.println((w.have && a.have) ? F("[SUMMARY] Base checks PASS") : F("[SUMMARY] One or more checks FAIL - seed NVS before powering heater/fan!"));
}
void scanI2CBus(TwoWire& bus, const char* name) {
  Serial.printf("\nScanning %s\n", name);
  for (uint8_t addr=1; addr<127; addr++) {
    bus.beginTransmission(addr);
    if (bus.endTransmission() == 0) Serial.printf("Found device at 0x%02X\n", addr);
  }
}

// ===========================
// WiFi + Web routes
// ===========================
void setupWifi() {
  WifiCreds c = loadWifiCreds();
  if (c.have) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(c.ssid.c_str(), c.pass.c_str());
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) { delay(300); Serial.print("."); }
    Serial.println();
    if (WiFi.status() == WL_CONNECTED) {
      Serial.printf("WiFi STA connected, IP=%s\n", WiFi.localIP().toString().c_str());
      if (MDNS.begin(MDNS_NAME)) { mdnsActive = true; Serial.println("mDNS started"); }
      initNtp();
      return;
    }
  }
  WiFi.mode(WIFI_AP);
  WiFi.softAP(DEFAULT_AP_SSID, DEFAULT_AP_PASS);
  Serial.printf("WiFi AP gestart: %s IP=%s\n", DEFAULT_AP_SSID, WiFi.softAPIP().toString().c_str());
}
void setupWebRoutes() {
  server.on("/", handleRoot);
  server.on("/guide.html", handleGuide);
  server.on("/status", handleStatus);
  server.on("/wifi-status", handleWifiStatus);
  server.on("/settings", HTTP_POST, handleSettings);
  server.on("/alarm-reset", HTTP_POST, handleAlarmReset);
  server.on("/settings-auth.html", handleSettingsAuthPage);
  server.on("/settings-auth", HTTP_POST, handleSettingsAuthPost);
  server.on("/log", handleLog);
  server.on("/heater", HTTP_GET, handleHeaterPage);
  server.on("/heater", HTTP_POST, handleHeaterPost);
  server.on("/test/pwm", handleTestPwm);
  server.on("/test/override", handleTestOverride);
  server.on("/setpoints", HTTP_POST, handleSetpoints);
  server.on("/history", handleHistory);
  server.onNotFound([](){
    String path = server.uri();
    if (path.endsWith("/")) path += "index.html";
    if (LittleFS.exists(path)) {
      File f = LittleFS.open(path, "r");
      server.streamFile(f, getContentType(path)); f.close();
    } else server.send(404, "text/plain", "Not found");
  });
}

// ===========================
// Setup
// ===========================
void setup() {
  Serial.begin(115200);
  delay(200);
  esp_err_t err = nvs_flash_init();
  if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    nvs_flash_erase(); nvs_flash_init();
  }
  bool haveLim = false;
  uint8_t lim = loadHeaterSoftLimitFromNvs(haveLim);
  if (haveLim) setHeaterLimit(lim); else saveHeaterSoftLimitToNvs(g_heaterSoftLimitPct);

  Wire.end();
  printPrePowerChecklist();

  pinMode(HEATER_PIN, OUTPUT);
  pinMode(FAN_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  pinMode(FAN1_TACH_PIN, INPUT);
  pinMode(FAN2_TACH_PIN, INPUT);
  attachInterrupt(FAN1_TACH_PIN, fan1TachIsr, FALLING);
  attachInterrupt(FAN2_TACH_PIN, fan2TachIsr, FALLING);

  // =============================================
  // FeatherS3D - LDO2 voedingsrail inschakelen
  // Board I2C2 (sensor 2, SCL=IO15, SDA=IO16) wordt gevoed uit LDO2.
  // LDO2 staat UIT bij boot. IO39 HIGH = LDO2 3V3 aan.
  // Dit MOET gebeuren VOOR I2CBus1.begin() / scan / sht45_2.begin(),
  // anders heeft sensor 2 geen voeding en krijg je err=270 / nan.
  //
  // Dit is exact wat de UM-library doet met:
  //   #include <UMSeriesD.h>
  //   UMSeriesD umseriesd;
  //   umseriesd.begin();
  //   umseriesd.setLDO2Power(true);
  // Wij doen het direct via IO39, zonder extra library. Dat is hier
  // veiliger, omdat umseriesd.begin() ook andere board-peripherals
  // initialiseert (o.a. I2C voor de fuel gauge) en dat kan botsen met
  // onze eigen TwoWire(0)/TwoWire(1) opzet hieronder.
  // =============================================
  pinMode(LDO2_PWR_EN_PIN, OUTPUT);
  digitalWrite(LDO2_PWR_EN_PIN, HIGH);
  Serial.println("[PWR] LDO2 aan (IO39 HIGH), I2C2 / sensor 2 krijgt nu 3V3");
  delay(100);  // LDO2 + sensor 2 even laten opstarten voor de I2C-scan

  I2CBus0.begin(I2C1_SDA, I2C1_SCL, 100000);  // board I2C1: sensor 1 + MAX17048 (0x36)
  I2CBus1.begin(I2C2_SDA, I2C2_SCL, 100000);  // board I2C2: sensor 2, voeding via LDO2
  scanI2CBus(I2CBus0, "I2C1 (sensor1)");
  scanI2CBus(I2CBus1, "I2C2 (sensor2, LDO2)");
  sht45_1.begin(I2CBus0, SHT45_I2C_ADDR_44);
  sht45_2.begin(I2CBus1, SHT45_I2C_ADDR_44);

  initPwm();
  S.fanCmdPct = 0; S.heaterCmdPct = 0; applyOutputs();

  if (!LittleFS.begin(true)) appendLog("LittleFS mount failed");
  else appendLog("LittleFS mounted");
  if (!LittleFS.exists(HISTORY_FILE)) {
    File f = LittleFS.open(HISTORY_FILE, FILE_WRITE);
    if (f) { f.println("Millisec;Timestamp;WifiMode;TempC;RH;SetpointC;FanPct;FanRPM;HeaterPct;Faults"); f.close(); }
  }
  if (AUTH_USE_NVS && seedAuthIfEmpty()) appendLog("Auth creds seeded in NVS");
  #if FORCE_NVS_ERASE_ON_BOOT
    Preferences p; p.begin("wifi", false); p.clear(); p.end();
  #endif

  setupWifi();
  setupWebRoutes();
  server.begin();
  initNextion();

  Serial.println("Climate Control init OK");
  appendLog("Climate Control init OK");
}

// ===========================
// Loop (FIX 4)
// ===========================
void loop() {
  static uint32_t lastSensorMs = 0, lastControlMs = 0, lastDisplayMs = 0, lastHistoryMs = 0;
  uint32_t now = millis();

  // 1. Sensoren: 1x per 2 sec
  if (now - lastSensorMs >= 2000) {
    lastSensorMs = now;
    float t1=NAN, h1=NAN, t2=NAN, h2=NAN;
    // FIX 13-12: foutcode bewaren, anders zie je in /status nooit WAAROM S2 leeg blijft.
    // 0 = ok. Elke andere waarde = I2C / sensor fout, S2 blijft dan op oude waarde / NAN.
    int e1 = sht45_1.measureHighPrecision(t1, h1);
    int e2 = sht45_2.measureHighPrecision(t2, h2);
    g_sht1Err = e1; g_sht2Err = e2;
    if (e1 == 0) { state.sensor1Temp=t1; state.sensor1Hum=h1; }
    else if (e1 != -1) { Serial.printf("[SHT1] meet-fout err=%d\n", e1); }
    if (e2 == 0) { state.sensor2Temp=t2; state.sensor2Hum=h2; }
    else { Serial.printf("[SHT2] meet-fout err=%d (S2 Temp/RV blijven --.-)\n", e2); }
    if (isfinite(state.sensor1Temp) && isfinite(state.sensor2Temp))
      state.currentTemp = (state.sensor1Temp + state.sensor2Temp)/2.0f;
    else if (isfinite(state.sensor1Temp)) state.currentTemp = state.sensor1Temp;
    else if (isfinite(state.sensor2Temp)) state.currentTemp = state.sensor2Temp;
    if (isfinite(state.sensor1Hum) && isfinite(state.sensor2Hum))
      state.currentHum = (state.sensor1Hum + state.sensor2Hum)/2.0f;
    else if (isfinite(state.sensor1Hum)) state.currentHum = state.sensor1Hum;
    else if (isfinite(state.sensor2Hum)) state.currentHum = state.sensor2Hum;
  }

  // 2. Regeling: 1x per 5 sec - FIX 4, dit werd vroeger nooit aangeroepen
  if (now - lastControlMs >= 5000) {
    lastControlMs = now;
    // Override auto-off na 30 sec
    if (g_testOverride && now - g_overrideStartMs > 30000) {
      g_testOverride = false;
      appendLog("[TEST] Override auto-OFF na 30s");
    }
    if (!g_testOverride) computePwmCommands();
    applyFailsafes(); // ALTIJD, ook in override
  }

  // 3. Outputs + RPM + watchdog
  applyOutputs();
  computeFanRpms();
  pwmWatchdog();
  updateBuzzer();

  // 4. Display + log: 1x per sec
  if (now - lastDisplayMs >= 1000) {
    lastDisplayMs = now;
    DisplayData d;
    d.temperature = state.currentTemp; d.humidity = state.currentHum;
    d.tempSetpoint = state.tempSetpoint; d.humiditySetpoint = state.humSetpoint;
    d.fanPct = S.fanCmdPct; d.heaterPct = S.heaterCmdPct;
    d.fanRpm = g_fan1Rpm; d.fan2Rpm = g_fan2Rpm;
    d.alarm = (S.faults != FAULT_NONE);
    d.ipAddress = (WiFi.status()==WL_CONNECTED) ? WiFi.localIP().toString() : WiFi.softAPIP().toString();
    d.wifiMode = (WiFi.status()==WL_CONNECTED) ? "STA" : "AP";
    d.uptimeSeconds = millis()/1000; d.faults = S.faults;
    // FIX 13-12: tacho-waarschuwing, geen kick. Zo zie je in /log of Fan2 tacho dood is.
    if (S.fanCmdPct > 0) {
      if (g_fan1Rpm == 0) Serial.println("[TACH] Waarschuwing: Fan1 bevolen maar RPM=0 (geen pulsen?)");
      if (g_fan2Rpm == 0) Serial.println("[TACH] Waarschuwing: Fan2 bevolen maar RPM=0 (geen pulsen?) - Fan2 draait wel, dus tacho-lijn kapot / geen pull-up / verkeerde pin");
    }
    updateNextion(d);
    logInfoSnapshot();
  }

  // 5. Web + Nextion - nooit blokkeren
  server.handleClient();
  processNextionEvents();

  // Nextion knoppen verwerken
  NextionEvent ev = getNextionEvent();
  if (ev == NextionEvent::TempPlus) state.tempSetpoint = constrain(state.tempSetpoint + 0.5f, 10, 50);
  if (ev == NextionEvent::TempMinus) state.tempSetpoint = constrain(state.tempSetpoint - 0.5f, 10, 50);
  if (ev == NextionEvent::HumPlus) state.humSetpoint = constrain(state.humSetpoint + 1.0f, 20, 70);
  if (ev == NextionEvent::HumMinus) state.humSetpoint = constrain(state.humSetpoint - 1.0f, 20, 70);
  if (ev == NextionEvent::AlarmReset) tryClearLatch();

  // 6. History: elke 4 uur
  if (now - lastHistoryMs >= HISTORY_INTERVAL_MS) {
    lastHistoryMs = now; appendHistoryRecord();
  }
}