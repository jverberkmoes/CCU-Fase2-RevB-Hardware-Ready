# Climate Control – Welding Filler Materials_Fase_2 (UM FeatherS3D / ESP32)
  Project     : Climate Control Welding Filler Materials_Fase_2 (Unexpected Maker FeatherS3D / ESP32) 
  Author      : Jos Verberkmoes
  Subject     : Climate Control - Welding Filler Materials
  Created     : 9 December 2025
  Updated     : 5 november 2026
  File        : \README.md
  Purpose     : PlaformIO Project READ.md Description File
  Description : Slimme en robuuste klimaatregeling voor geconditioneerde opslag van hoogwaardige lasdraad. 
                Dual I²C (SHT45 + Nextion 5"), fan/heater via PWM, failsafes, web-endpoints voor status en alarm-reset.
  Sources     : In collaboration with Dronebot, ChatGPT, tuned and finalized with Co-Pilot
  
### Hardware & Pinout
   - Board	   : Adafruit FeatherS3D (ESP32-S3)
   - Pins:
   - GPIO07 :  RESET_PIN NVS (Non-Volatile-Storage) Momentary Button GPIO07--> Button-->GND: HIGH naar LOW 
   - GPIO08 : Bus0 I2C1 SDA - SHT45-1 sensor
   - GPIO09 : Bus0 I2C1 SCL - SHT45-1 sensor
   - GPIO15 : Bus1 I2C2 SCL - SHT45-2 sensor
   - GPIO16 : Bus1 I2C2 SDA - SHT45-2 sensor
   - GPIO10 : HEATER_PIN (LEDC PWM) Stuurt temperatuur van de Heater
   - GPIO11 : FAN_PIN    (LEDC PWM) Stuurt FAN 1 en FAN 2 aan om gelijke snelheid te hebben
   - GPIO12 : Digital Buzzer
   - GPIO33 : FAN 1 - Tacho/Signal RPM
   - GPIO38 : FAN 2 - Tacho/Signal RPM 
   - PWM    : 10 kHz, 12-bit (0..4095) (PWM=Pulse Width Modulation) 
   - RX     : RX Nextion screen
   - TX     : TX Nextion screen

   - 
  ## Hardware spanningen (voltages)
  3.3V in:	
  - Processor (tbv LDO1/I2C2 en LDO2/I2C1)
  - DFRobot Mosfet (sturing voeding heatpad)
  - DFRobot Digital Buzzer
  5V in:
  - Nextion 5" Touchsceen
  12V in:
  - DFRobot Mosfet (voeding heatpad)
  - LM2596 Buck converters
  - Raadzaam: hardware thermische zekering in serie met heater + MOSFET gate-pulldown.

  ## Sneltest
   Stap 1: data/index.html plaatsen.
   Stap 2: LittleFS.begin(...) + handleRoot() in code, route registreren.
   Stap 3: scripts/auto_uploadfs.py + ini‑regel toevoegen.
   Stap 4: Clean → Upload (PlatformIO).
   Stap 5: Seriële monitor check: “LittleFS mounted”.
   Stap 6: Open http://<device-ip>/ → je HTML‑statuspagina zou zichtbaar moeten zijn.

   Bij STA‑mode: het IP staat in je seriële log (“Connected. IP: …”). Bij fallback SoftAP: http://192.168.4.1/.  
 
 ## Boot
 - ESP32 verbindt met Distrian. IP wordt gelogd op Serial.
   Als verbinden binnen 20s faalt ⇒ fallback naar SoftAP:
   SSID: ClimateControlWFM, Pass: wfmaterials, IP: 192.168.4.1
 
 ## Failsafe Testscenario’s
    Overheat: temp > 65°C ⇒ fan 100%, heater 0%, latch aan; /alarm/reset pas OK bij temp < 60°C.
    Temp-sensor fail: simuleer NaN ⇒ heater 0%, fan ≥50%.
    RH-sensor fail: simuleer NaN ⇒ fan ≥30%.
    ADC fail: pot los ⇒ setpoint = 25°C, fault ADC_POT.
    PWM stall: tijdelijk outputs niet schrijven ⇒ driver herstart binnen 2s.
 
 ## LittleFS auto_upload   
    board_build.filesystem = littlefs zorgt dat het LittleFS image wordt gebouwd en geüpload i.p.v. SPIFFS. (ESP32 Arduino core ondersteunt LittleFS out‑of‑the‑box.)
    Snel testen:
    PIO: Build → PIO: Upload (na firmware upload zou je “[extra_scripts] Uploading LittleFS data…” moeten zien).
    Los wanneer nodig: pio run -t buildfs en pio run -t uploadfs.
    Als het nog faalt, geef me even de preciese console‑error (tekst). Dan pas ik het script aan op jouw setup (soms is een absolute pad naar Python nodig in exotische installaties).
 ## Gele labels en iconen positioneren (aanpassen naar Nextion screen!!!)
    ** Display 1 (Temperature):
    Plaats thermometer‑icoon + tekst “Temperature” in gele zone (y ≈ 0–14).
    Toon waarde en heater‑duty onderin (blauwe zone).
    Heater‑icoon rechtsboven wanneer actief.   
    ** Display 2 (Humidity):
    Plaats druppel‑icoon + label “Humidity” bovenin (geel).
    Toon waarde en fan‑duty onderin (blauw).
    Fan‑icoon rechtsboven wanneer actief (geel).
    Als jouw gele band 32 px hoog is (sommige varianten): verschuif de blauwe content naar y ≥ 32; dan blijft alles bovenin geel.
    ** Kleuren: donkerblauw basisthema (--bg, --card) met gele accentlijnen en knoppen (--accent).
    Header‑accent: subtiele gele bovenrand die het OLED‑geel imiteert.
    Section titles: hebben een gegradueerde gele lijn rechts van de titel.
    Typografie & spacing: compact, met mono voor meetwaarden.
    Wil je de gele tint iets warmer of koeler? Pas --accent en --accent-2 aan (#ffd54a → warmer, #ffeb3b → klassiek).
 
 ## ESD mini‑checklist (voor UM-FeatherS3)
    De ESP32‑S3 modules (zeker compacte Feather‑varianten) zijn ESD‑gevoelig. 
    Om problemen te voorkomen:
    - Polsband + antistatische mat gebruiken tijdens solderen/handlen.
    - ESD‑veilige soldeerbout (geaard), tip schoon & niet oververhitten.
    - Vóór aanraken: even aarden (bijv. metalen geaard chassis).
    - Vermijd fleece/kunststof kleding die statisch kan laden.
    - Opslag/transport in ESD‑zak; niet los in kunststof bakjes.
    - Aanraakpunten: raak liever GND‑vlak of connector schild aan dan pinheaders/topside IC’s.
    - Voeding: gebruik een geaard labvoeding of USB‑bron; scheid grounds netjes, vooral met jouw MOSFET’s/heaterpad.
    
    Pre‑power checklist (FeatherS3 / ESP32‑S3 + fan/heater)  
       Doel: ESD‑veilig werken, shorts uitsluiten, correcte polariteit en pinout bevestigen, en veilig opstarten zonder belasting.
       A. ESD & Werkplek
          - Antistatische polsband aan geaarde mat / chassis.
          - Geaarde soldeerbout; geen zwevende voedingen.
          - ESD‑zak voor opslag/transport; raak bij hanteren GND/shield aan i.p.v. de IC’s.
       B. Visuele inspectie (10× loep indien mogelijk)
          - Solder joints: geen bruggen, voldoende tin, geen “cold joints”.
          - Pin headers: recht en volledig doorverbonden; geen scheve pennen.
          - MOSFET/SSR: oriëntatie (gate/drain/source) klopt, koellichamen vrij van kortsluiting.
          - Flyback diode (bij DC fan/relais): correct gepolariseerd (katode naar +).
          - Kabellabels & kleuren kloppen met schema (KiCad) en jouw config.h pinouts.
       C. Continuïteit en shorts (multimeter)
          - GND↔VCC (5 V/3.3 V): geen korte verbinding (weerstand doorgaans > kΩ bij uit).
          - Output‑paden: meet tussen gate en source; geen onverwachte lage weerstand.
          - Heater‑pad: meet weerstand van element (verwacht vaste ohmse waarde; geen ∞/0).
          - Fan‑pad: meet polariteit en impedantie; geen kort naar GND of VCC.
       D. Voeding & rails
          - Eerst USB‑voeding (PC of geaarde lab‑voeding via USB‑C), zonder fan/heater aangesloten.
          - Check 3.3 V‑rail op board: 3.25–3.35 V is normaal.
          - Ruststroom FeatherS3: typisch < 100 mA idle (afhankelijk van WiFi/OLEDs).
          - Geen ruisende of oververhitte regulator → stop bij afwijkingen.
       E. Eerste boot (zonder belasting)
          - Seriële monitor open (115200).
          - Kijk naar logs: mount LittleFS, WiFi connect (of fallback AP), HTTP server started.
          - Test web UI: http://<device-ip>/ → status en /settings, /settings-auth.
          - Test /status zonder fan/heater aangesloten → dit bevestigt MCU, sensors en UI.
       F. Aansluiten fan/heater (gefaseerd)
          - Fan alleen: Fan op MOSFET/driver, geen heater. Start → verander setpoint/vocht om fan duty te zien (0–100%).
          - Heater alleen (met hardware thermische zekering in serie!):
          - Begin met lage setpoint; kijk naar duty‑opbouw.
          - Noodstop bereikbaar houden (voeding/zekering).
          - Samen: Fan + heater, monitor temperatuurgradient; let op overshoot en failsafes.
       G. Failsafe‑tests
          - Overheat: simuleer (warm uw sensor voorzichtig) ⇒ heater 0%, fan 100%, latch aan; /alarm/reset blokkeert tot veilig.
          - Sensor fail: simuleer disconnect/NaN ⇒ fan baseline/failsafe actief, heater uit.
          - Pot fail: setpoint valt terug naar 25 °C.
          - PWM stall: check watchdog log & automatische herstart.
        Tip: log tijdelijk fan/heater stroom met een inline USB power meter of DC ammeter bij test—handig voor vroegtijdige detectie van afwijkingen.
 
 ## Upload zoals gewoonlijk; auto_uploadfs.py pusht het FS‑image mee.
    Open:
    - Status: http://<device-ip>/
    - Auth page: http://<device-ip>/settings-auth (browser zal om user/pass vragen)   
 
 ## Good Practices
    Schakel heater pas aan na eerste geldige sensorlezing.
    Gebruik brown-out detectie en MCU WDT.
    Shield & filter sensorkabels; low-pass op ADC tegen ruis. 
    
### Program structure and files - PlatformIO IDE (Interactive Development Environment)
 ## Project folder structure
   Climate_Control_Welding_Filler_Materials/
   ├── .pio
   ├── .vscode  
   ├── data/index.html
   ├── data/fan-heater-testing.html
   ├── data/heater-limiet.html
   ├── data/guide.html
   ├── data/log.html
   ├── data/settings-auth.html
   ├── data/style.css
   ├── include/config.h
   ├── include/icons.h
   ├── include/nextion.h
   ├── information/bom
   ├── information/doc
   ├── information/firmware
   ├── information/kicad
   ├── lib/readme   
   ├── scripts/auto_uploadfs.py   
   ├── src/main.cpp
   ├── src/nextion.cpp
   ├── .gitattributes   
   ├── .gitignore
   ├── platformio.ini  
   ├── readme.log.txt
   ├── README.md (dit bestand!) 
 
 ## Software-architectuur
   - include/config.h` → alle tunables (pins, thresholds, KP’s, WiFi)
   - src/main.cpp` → implementatie (I²C, P-regeling, failsafes, webserver)
   - src/nextion.cpp -> afhandeling screen in-/output
   - platformio.ini` → board/env (ongewijzigd)
 
 ## Build & Upload
   - Open folder in VS Code met PlatformIO.
   - Zorg dat `config.h` in `/include` staat, geen duplicaten elders.
   - Build → Upload (USB COM-poort uit `platformio.ini`).
 
 ## JSON
 {
  "temp_C": 31.2,
  "rh_pct": 46.0,
  "setpoint_C": 28.0,
  "fan_pct": 35,
  "heater_pct": 60,
  "faults_hex": "0x00000000",
  "latched": false
 }

### Project notes
 ## Features
 - **Sensors & UI**
  - SHT45-1 (Temp/RH) op **Bus0** (address 0x44)
  - SHT45-2 (Temp/RH) op **Bus1** (address 0x44)
  **Regeling**
  - **P-regelaar** voor heater (proportioneel 0–100% PWM)
  - **P-regelaar** voor fan op vocht + extra airflow bij temp-overshoot
  - Baseline ventilatie
  **Failsafes**
  - Overheat (**≥65°C**) ⇒ heater **OFF**, fan **100%**, **latched alarm**
  - Temp-sensor fail ⇒ heater **OFF**, fan **≥50%**
  - RH-sensor fail ⇒ fan **nooit uit** (≥30%)
  - ADC (potmeter) sanity ⇒ setpoint **25°C** default
  - PWM/MOSFET watchdog ⇒ LEDC-driver herstart bij stall
  **Log**
  - Seriële 1 Hz statusregel met faults & latch

### WiFi & Web
    De Climate Control Unit (CCU) is via WiFi te bereiken. Er zijn twee manieren gebouwd om dat te kunnen.
    Een via STA-methode en een via SoftAP methode. De laatste is een fallback.
   
    Bij de STA-methode zoekt de CCU de WiFi van de omgeving. In de Laan van Klapwijk 4 in Pijnacker wordt standaard gezocht en verbinding gemaakt 
    met de WiFi die er in huis beschikbaar is.
    Om vervolgens naar de GUI (web General User Interface) van de CCU te gaan gebruik dan URL http://climatecontrol.local/index.html
   
    Bij de SoftAP-methode fungeert de CCU als autonome DHCP. Door aan te melden kom je op de website maar ben je NIET meer verbonden met internet. 
    Dit voor later gebruik om hackers geen enkele kans te geven. 

 ## HEEL BELANGRIJK!!
    Het systeem wordt, omdat het nog in ontwikkelfase zit, **opgestart in override modus van de defaults.** Dat wil zeggen dat je allerlei instellingen waaronder 
	de fan en heater instelling kunt wijzigen om ze te testen. De instellingen kun je via de website wijzigen of via URL-commando's. Je krijgt altijd een response!
	** aanpassen override
	Override ON : http://<url of device-ip>/test/override?enable=1 bv http://climatecontrol.local/test/override?enable=1
	Override OFF: http://<url of device-ip>/test/override?enable=0 bv http://climatecontrol.local/test/override?enable=0	
	Als ovveride uit staat werkt de CCU autonoom. Zodra je via de website of url wijzigingen aanbrengt spring het systeem automatisch in ovverride.
	** opvragen status
	Status: http://<url of device-ip>/status
	** aanpassen fan en/of heater 
	http://<url of device-ip>/test/pwm?fan=100&heat=30 of
	http://<url of device-ip>/test/pwm?fan=50 of
	http://<url of device-ip>/test/pwm?heat=20
	** reset systeem
	http://<url>/reset
    ** Alarm reset (overheat-latch clearnen):
    http://<device-ip>/alarm/reset
	Response:
    {"ok": true, "latched": false} → reset gelukt
    {"ok": false, "latched": true} → nog onveilig (temp te hoog)
 
 ## Web communicatie met ESP UM_FEATHERS3
    Web communicatie met de ESP verloopt via de JSON programmeertaal.
    Enkele meest gebruikte (voorbeeld) commando's:
    - `GET /status` → JSON status
    - `POST /alarm/reset` → reset latched alarm (alleen bij **veilige temp**)

## mDNS toevoegen (climatecontrol.local)
   mDNS maakt lokale naamresolutie eenvoudig: browsen naar http://climatecontrol.local/ i.p.v. het IP‑adres. 
	mDNS werkt op STA‑mode (verbonden met router); op SoftAP is mDNS doorgaans niet beschikbaar.
	Gebruik mDNS
   - Op Windows: mDNS werkt met Bonjour (meegeleverd o.a. bij iTunes) of recent Windows DNS‑SD support; vaak doet het het direct.
   - Op macOS/iOS: mDNS ingebouwd; ga direct naar http://climatecontrol.local/.
   - Op Linux: avahi-daemon/libnss-mdns; doorgaans al aanwezig.
   - Als naamconflict optreedt, kies evt. een andere hostname (bv. climate-ctrl.local).   

## STA en SoftAP endpoint
  - WiFi **STA** (STAtion via jouw router) met fallback **SoftAP**
   - STA en SoftAP algemene informatie:
     In draadloze netwerkcontexten staat STA voor Station, terwijl SoftAP staat voor Software Enabled Access Point. 
	  Het belangrijkste verschil is de rol die het apparaat in het netwerk speelt: 
   
   - STA-modus (Station-modus): In deze modus gedraagt een apparaat (zoals een laptop,    
     smartphone of IoT-module) zich als een client en 
	  maakt het verbinding met een bestaand draadloos netwerk dat door een Access Point (AP) wordt gehost, zoals een thuisrouter. 
	  Het apparaat gebruikt het netwerk voor toegang tot internet of andere netwerkbronnen.
   
   - SoftAP-modus (Software Enabled Access Point-modus): In deze modus fungeert het 
     apparaat zelf als een Access Point of hotspot, 
	  waardoor andere apparaten er verbinding mee kunnen maken en een lokaal netwerk kunnen vormen. Deze functie is softwarematig ingeschakeld, vandaar de naam 'SoftAP'. 
     Kortom: een STA is een gebruiker van een bestaand netwerk, terwijl een SoftAP een maker en host van een netwerk is. 
	  Apparaten kunnen soms ook tegelijkertijd in beide modi werken (concurrent mode), waarbij ze zowel verbinding maken met een netwerk als zelf een hotspot uitzenden. 

 ## STA-modus defaults
    Default WiFi credentials staan in \include\config.h
    - #define WIFI_USE_STA   1
    - #define WIFI_STA_SSID  "Arcnick"
    - #define WIFI_STA_PASS  "Lyanna#2019"
 
 ## SoftAP-modus defaults
   Default WiFi credentials staan in \include\config.h
   - #define WIFI_USE_STA   0
   - #define WIFI_SOFTAP_SSID  "ClimateControlWFM"
   - #define WIFI_SOFTAP_PASS  "wfmaterials"
 
 ## Login   
   Login (nodig mocht de website erom vragen bij wijzigen instellingen):
   Username: admin
   Password: climate

 ## STA of SA verlmedling op OLED  
   Password: Climate   - STA status   : OLED2 toont S in cirkel rechtsonder. Webserver bereikbaar op je router IP. Mislukte STA forcering → AP start met dynamische SSID.
   - SoftAP status: OLED2 toont A in circel rechtsonder. Verbind met AP → captive portal redirect onbekende URLs naar /settings.
   - Gebruik STA (verbinden met jouw router), fallback naar SoftAP bij mislukte connect
        **#define WIFI_USE_STA   1 // 1=STA modus (default), 0=SoftAPWeb
   - SoftAP gegevens (fallback)
        **#define WIFI_AP_SSID   "ClimatCtrl_WF"
        **#define WIFI_AP_PASS   "wfmaterials"
   - Seed-instellingen voor eerste boot als NVS leeg is (wordt eenmalig in NVS gezet)
        **#define DEFAULT_WIFI_SSID  "Arcknick"  
	    **#define DEFAULT_WIFI_PASS  "Lyanna#2019"	  - Terminal output bij start: 
   - Connected. IP: 192.168.2.119 (varieert afhankelijk van omgeving waarmee verbonden is)
   - mDNS started: http://climatecontrol.local/
      HTTP server started on port 80
      Climate Control init OK
      - Over DHCP
      -  In STA-modus: jouw router is DHCP-server → ESP32 krijgt IP in jouw netwerk (192.168.2.x).
      -  In SoftAP-modus: ESP32 is zelf DHCP-server → IP-range 192.168.4.x, gateway = 192.168.4.1.
         Dit is standaard en prima; je hoeft niets aan te passen.
         Wat je in de monitor ziet is geen fout of blokkerende loop, maar normale logging van de ESP32 WebServer:
    - Monitor output:
      Elke regel [WebServer.cpp:285] handleClient(): New client: betekent dat een browser of script een HTTP-request doet (bijv. /status).
      De daaropvolgende [Parsing.cpp:...] regels zijn de headers van die HTTP-request.
      Dit gebeurt continu zolang je browser de pagina open heeft of periodiek /status opvraagt (bijvoorbeeld via JavaScript polling).
      Dus: dit is goed gedrag. Je applicatie draait, reageert op requests, en blijft in de hoofdloop.

  
### Samenvatting: 
    - Failsafes + proportionele PWM, NVS‑gestuurde WiFi en Basic Auth.
    - HTML UI (dark‑blue + yellow accent), FS auto‑upload, icons op OLEDs met gele bovenband.
    - ALARM badge (rood) bij latched‑fault.
    - NVS /settings-auth voor het wijzigen van web‑credentials, zonder rebuild.
    - mDNS voor makkelijke toegang: http://climatecontrol.local/.	  

 ## Eindstatus van het project
    - Failsafes + PWM + NVS WiFi/Auth + FS auto-upload
    - Dark-blue/yellow UI met ALARM toggle
    - OLED icons (temp/humidity + fan/heater)
    - Basic Auth via NVS + /settings-auth
    - Pre-Power Checklist in Serial
    - mDNS voor makkelijke toegang	  
