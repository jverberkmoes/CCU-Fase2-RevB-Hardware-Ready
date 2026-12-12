// Project   : Climate_Control_Welding_Filler_Materials_Fase_2
// Author    : Jos Verberkmoes
// Subject   : Climate Control - Welding Filler Materials
// Created   : 23 November 2025
// Updated   : 24 November 2026
// File      : \include\nextion.h
// Purpose   : Declaraties voor Nextion touchscreen
// Sources   : Dronebot Workshop, ChatGPT and tuned and finalized with Co-Pilot and Meta AI

#pragma once
#include <Arduino.h>
#include <config.h>

struct DisplayData {
  float tempSetpoint = 0;
  float humiditySetpoint = 0;
  float temperature = NAN;
  float humidity = NAN;
  uint8_t fanPct = 0;
  uint8_t heaterPct = 0;
  uint16_t fanRpm = 0;
  uint16_t fan2Rpm = 0; // NIEUW: Fan-2
  bool alarm = false;
  String ipAddress;
  String wifiMode;
  uint32_t uptimeSeconds = 0;
  uint32_t faults = 0;
};

enum class NextionPage { Boot, Home, Settings, Diagnostics, Alarm };

enum class NextionEvent {
  None,
  TempPlus, TempMinus,
  HumPlus, HumMinus,
  AlarmReset,
  GoHome, GoSettings, GoDiagnostics, GoAlarm
};

// Namen zoals ze in je Nextion Editor heten
// Pas deze aan als ze in jouw .HMI anders heten!
namespace NextionObjects {
  constexpr char TEMP[]      = "tTemp";
  constexpr char HUM[]       = "tHum";
  constexpr char SETPOINT[]  = "tSetpoint";
  constexpr char SETHUM[]    = "tSetHum";
  constexpr char FANRPM[]    = "fanRpm";
  constexpr char FAN2RPM[]   = "fan2Rpm";
  constexpr char FANPCT[]    = "fanPct";
  constexpr char HEATERPCT[] = "heaterPct";
  constexpr char ALARM[]     = "alarmText";
  constexpr char IPADDR[]    = "tIP";
  constexpr char WIFIMODE[]  = "tWiFi";
  constexpr char UPTIME[]    = "tUptime";
  constexpr char FAULTS[]    = "tFaults";
  constexpr char ALARMTEXT[] = "tAlarm";
  constexpr char ALARMSTATE[] = "alarmState";
  constexpr char SETTEMP[]   = "setTemp";
  constexpr char SETHUM2[]   = "setHum";
}

void initNextion();
void updateNextion(const DisplayData& data);
void setNextionPage(NextionPage page);
void updateHomePage(const DisplayData& data);
void updateDiagnosticsPage(const DisplayData& data);
void updateAlarmPage(const DisplayData& data);
void updateCurrentPage(const DisplayData& data);
void updateSettingsPage(const DisplayData& data);
void processNextionEvents();

NextionEvent getNextionEvent();
NextionPage getNextionPage();