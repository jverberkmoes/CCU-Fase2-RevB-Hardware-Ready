// Project   : Climate_Control_Welding_Filler_Materials_Fase_2
// Author    : Jos Verberkmoes
// Subject   : Climate Control - Welding Filler Materials
// Created   : 11 Decmeber 2026
// Updated   : 11 December 2026
// File      : src/nextion.cpp
// Doel      : Nextion touchscreen aansturen + knoppen uitlezen
// Protocol  : Elk commando eindigt met 0xFF 0xFF 0xFF
//             Nextion stuurt bij een knop: 0x65 PageId CompId Event 0xFF 0xFF 0xFF
// Sources   : Dronebot Workshop, ChatGPT and tuned and finalized with Co-Pilot and Meta AI

#include <nextion.h>
#include <config.h>

// We gebruiken Serial2 voor Nextion, zodat Serial (USB) vrij blijft voor debug
// RX = GPIO17, TX = GPIO18 - zie config.h
HardwareSerial NextionSerial(2);

static NextionPage g_currentPage = NextionPage::Boot;
static volatile NextionEvent g_pendingEvent = NextionEvent::None;
static uint32_t g_lastSendMs = 0;

// ---- Low level helpers ----

static void nextionSendRaw(const String &cmd) {
  NextionSerial.print(cmd);
  NextionSerial.write(0xFF);
  NextionSerial.write(0xFF);
  NextionSerial.write(0xFF);
}

static void nextionSetText(const char* obj, const String &txt) {
  // Tekst met " eromheen, bv: tTemp.txt="24.5 C"
  // Let op: " in Nextion moet je escapen, dus geen " in je tekst gebruiken
  nextionSendRaw(String(obj) + ".txt=\"" + txt + "\"");
}

static void nextionSetNumber(const char* obj, int val) {
  nextionSendRaw(String(obj) + ".val=" + String(val));
}

static void nextionSetVisible(const char* obj, bool vis) {
  nextionSendRaw(String("vis ") + String(obj) + "," + (vis ? "1" : "0"));
}

static String fmtTemp(float v) {
  if (!isfinite(v)) return "--.- C";
  return String(v, 1) + " C";
}

static String fmtHum(float v) {
  if (!isfinite(v)) return "-- %";
  return String(v, 0) + " %";
}

// ---- Init ----

void initNextion() {
  NextionSerial.begin(9600, SERIAL_8N1, NEXTION_RX, NEXTION_TX);
  delay(100);
  // Nextion wakker maken + naar Home
  nextionSendRaw(""); // even leeg sturen om te syncen
  setNextionPage(NextionPage::Home);
}

NextionPage getNextionPage() { return g_currentPage; }

// ---- Pagina wisselen ----
// In Nextion Editor: page0 = boot, page1 = home, page2 = settings,
// page3 = diagnostics, page4 = alarm
// Pas deze nummers aan als jouw .HMI anders is!
void setNextionPage(NextionPage page) {
  g_currentPage = page;
  int p = 1;
  switch (page) {
    case NextionPage::Boot: p = 0; break;
    case NextionPage::Home: p = 1; break;
    case NextionPage::Settings: p = 2; break;
    case NextionPage::Diagnostics: p = 3; break;
    case NextionPage::Alarm: p = 4; break;
  }
  nextionSendRaw("page " + String(p));
}

// ---- Pagina updates ----
// We sturen alleen wat nodig is, en max 5x per seconde.
// Vroeger stuurde je elke loop, daardoor ging je Nextion haperen.

void updateHomePage(const DisplayData& d) {
  nextionSetText(NextionObjects::TEMP, fmtTemp(d.temperature));
  nextionSetText(NextionObjects::HUM, fmtHum(d.humidity));
  nextionSetText(NextionObjects::SETPOINT, fmtTemp(d.tempSetpoint));
  nextionSetText(NextionObjects::SETHUM, fmtHum(d.humiditySetpoint));
  nextionSetNumber(NextionObjects::FANRPM, d.fanRpm);
  nextionSetNumber(NextionObjects::FAN2RPM, d.fan2Rpm);
  nextionSetNumber(NextionObjects::FANPCT, d.fanPct);
  nextionSetNumber(NextionObjects::HEATERPCT, d.heaterPct);
  nextionSetText(NextionObjects::ALARM, d.alarm ? "ALARM" : "OK");
  nextionSetText(NextionObjects::IPADDR, d.ipAddress);
  nextionSetText(NextionObjects::WIFIMODE, d.wifiMode);
}

void updateSettingsPage(const DisplayData& d) {
  nextionSetText(NextionObjects::SETTEMP, fmtTemp(d.tempSetpoint));
  nextionSetText(NextionObjects::SETHUM2, fmtHum(d.humiditySetpoint));
}

void updateDiagnosticsPage(const DisplayData& d) {
  char buf[32];
  snprintf(buf, sizeof(buf), "%lu s", (unsigned long)d.uptimeSeconds);
  nextionSetText(NextionObjects::UPTIME, buf);
  snprintf(buf, sizeof(buf), "0x%02X", (unsigned)d.faults);
  nextionSetText(NextionObjects::FAULTS, buf);
  nextionSetText(NextionObjects::IPADDR, d.ipAddress);
  nextionSetText(NextionObjects::WIFIMODE, d.wifiMode);
  nextionSetNumber(NextionObjects::FANRPM, d.fanRpm);
  nextionSetNumber(NextionObjects::FAN2RPM, d.fan2Rpm);
  nextionSetNumber(NextionObjects::FANPCT, d.fanPct);
  nextionSetNumber(NextionObjects::HEATERPCT, d.heaterPct);
}

void updateAlarmPage(const DisplayData& d) {
  String txt = "OK";
  if (d.faults & 0x01) txt = "OVERHEAT! Heater uit, fans vol";
  else if (d.faults & 0x02) txt = "TEMP SENSOR FOUT";
  else if (d.faults & 0x04) txt = "RV SENSOR FOUT";
  else if (d.faults & 0x08) txt = "PWM STALL";
  nextionSetText(NextionObjects::ALARMTEXT, txt);
  nextionSetVisible(NextionObjects::ALARMSTATE, d.alarm);
}

void updateCurrentPage(const DisplayData& d) {
  switch (g_currentPage) {
    case NextionPage::Home: updateHomePage(d); break;
    case NextionPage::Settings: updateSettingsPage(d); break;
    case NextionPage::Diagnostics: updateDiagnosticsPage(d); break;
    case NextionPage::Alarm: updateAlarmPage(d); break;
    default: updateHomePage(d); break;
  }
}

void updateNextion(const DisplayData& d) {
  // Max 5x per seconde, anders verdrink je je Nextion in data
  uint32_t now = millis();
  if (now - g_lastSendMs < 200) return;
  g_lastSendMs = now;

  // Bij alarm altijd naar alarm-pagina
  if (d.alarm && g_currentPage != NextionPage::Alarm) {
    setNextionPage(NextionPage::Alarm);
  }
  updateCurrentPage(d);
}

// ---- Events van Nextion lezen ----
// Nextion stuurt bij een knop:
// 0x65 <pageId> <compId> <event> 0xFF 0xFF 0xFF
// event 0 = loslaten, 1 = indrukken. Wij reageren op loslaten.
//
// LET OP: deze compId's moet je afstemmen op jouw .HMI file!
// In Nextion Editor: klik op je knop, kijk bij .id
// Voorbeeld mapping die ik hier gebruik:
// Home (page 1): 1=Temp+, 2=Temp-, 3=Hum+, 4=Hum-, 5=Settings, 6=Diagnostics
// Settings (page 2): 1=Temp+, 2=Temp-, 3=Hum+, 4=Hum-, 5=Home
// Alarm (page 4): 1=Reset, 2=Home

void processNextionEvents() {
  while (NextionSerial.available() >= 7) {
    // Zoek naar start-byte 0x65
    if (NextionSerial.peek() != 0x65) { NextionSerial.read(); continue; }

    uint8_t buf[7];
    NextionSerial.readBytes(buf, 7);
    if (buf[4] != 0xFF || buf[5] != 0xFF || buf[6] != 0xFF) continue;

    uint8_t pageId = buf[1];
    uint8_t compId = buf[2];
    uint8_t event = buf[3];
    if (event != 0) continue; // Alleen op loslaten reageren

    // Pagina-navigatie
    if (pageId == 1 && compId == 5) { setNextionPage(NextionPage::Settings); continue; }
    if (pageId == 1 && compId == 6) { setNextionPage(NextionPage::Diagnostics); continue; }
    if (pageId == 2 && compId == 5) { setNextionPage(NextionPage::Home); continue; }
    if (pageId == 3 && compId == 1) { setNextionPage(NextionPage::Home); continue; }
    if (pageId == 4 && compId == 2) { setNextionPage(NextionPage::Home); continue; }

    // Acties - worden opgeslagen, main.cpp leest ze met getNextionEvent()
    if ((pageId == 1 || pageId == 2) && compId == 1) g_pendingEvent = NextionEvent::TempPlus;
    else if ((pageId == 1 || pageId == 2) && compId == 2) g_pendingEvent = NextionEvent::TempMinus;
    else if ((pageId == 1 || pageId == 2) && compId == 3) g_pendingEvent = NextionEvent::HumPlus;
    else if ((pageId == 1 || pageId == 2) && compId == 4) g_pendingEvent = NextionEvent::HumMinus;
    else if (pageId == 4 && compId == 1) g_pendingEvent = NextionEvent::AlarmReset;
  }
}

NextionEvent getNextionEvent() {
  NextionEvent e = g_pendingEvent;
  g_pendingEvent = NextionEvent::None;
  return e;
}