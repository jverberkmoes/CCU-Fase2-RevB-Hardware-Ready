# Project   : Climate_Control_Welding_Filler_Materials
# Author    : Jos Verberkmoes
# Subject   : Climate Control - Welding Filler Materials
# Created   : 23 November 2025
# Updated   : 29 oktober 2026
# File      : \scripts\auto_uploadfs.py 
# Purpose   : PlaformIO Project Auto Upload Script File for LittleFS
#             Elke keer als je Upload doet, wordt direct daarna ook de FS‑image (inhoud van data/) naar de ESP32 gepusht. Geen handmatig pio run -t uploadfs meer.
# Sources   : Dronebot Workshop, ChatGPT and tuned and finalized with Co-Pilot


# scripts/auto_uploadfs.py
from SCons.Script import Import
import sys, os
Import("env")

def after_firmware_upload(source, target, env):
    # Betrouwbaar PlatformIO-commando via Python module (werkt op Win/macOS/Linux)
    pio_cmd = f'"{sys.executable}" -m platformio run -t uploadfs'
    env_name = env.get("PIOENV") or os.environ.get("PIOENV", "")
    if env_name:
        pio_cmd += f" -e {env_name}"

    print(f"\n[extra_scripts] Uploading LittleFS data for env '{env_name}' ...")
    print(f"[extra_scripts] Running: {pio_cmd}")
    env.Execute(pio_cmd)

# Hook na 'upload' (firmware upload klaar → uploadfs starten)
env.AddPostAction("upload", after_firmware_upload)