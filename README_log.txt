# Climate Control – Welding Filler Materials_Fase_2 (FeatherS3 / ESP32)
  Project   : Climate Control Welding Filler Materials_Fase_2 (Unexpected Maker FeatherS3D / ESP32) 
  Author    : Jos Verberkmoes
  Subject   : Climate Control - Welding Filler Materials
  Created   : 9 December 2025
  Updated   : 3 december 2026
  File      : \README_log.txt
  Purpose   : PlaformIO Project READ.md Description File
  Sources   : In collaboration with Dronebot, ChatGPT and tuned and finalized with Co-Pilot

Robuuste klimaatregeling voor lasdraad-opslaan: FeatherS3D ESP-32 processor,dual I2C, Sensirion SHT45 Temp/RH sensor, Nextion 5" touchscreen, fan/heater via PWM, failsafes, web-endpoints voor status en alarm-reset.


### Nieuwe functionaliteit: Web Log
- `/log` geeft laatste 100 logregels terug (setup + runtime).
- `/log.html` toont log in browser met auto-refresh.

#### Hoe werkt het?
- Essentiële setup-informatie (WiFi, FS, HTTP server) wordt naar logbuffer geschreven.
- Runtime status elke seconde toegevoegd.

#### Configuratie
- Toggle in config.h:
  #define LOG_ENABLE_WEB 1

#### Routes
- `/` → index.html
- `/status` → JSON status
- `/log` → plain text log
- `/log.html` → HTML logpagina

#### Upload
- Plaats HTML + CSS in data/ en gebruik PlatformIO uploadfs.

#### Gebruik
- Open http://<device-ip>/log.html voor live log.

Date : 25 November 2026 
Developer : Jos Verberkmoes 
Company : Distrian, Eersel, The Netherlands 
Description : The CCU (Climate Control Unit) is a system that regulates the temperature and relative humidity inside a storage cabinet. 
Phase 2, which follows Phase 1, represents a more professional version of the effective prototype. 
The objective is to store—or preserve—high-quality welding wire within specified limits for temperature and relative humidity. 
Phase 2 will be completed by mid-2027. Lessons learned from phases 1 and 2 will be applied in phase 3 to develop a production-ready system. 
Phase 3 is expected to be finished by the end of 2027.

