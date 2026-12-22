# Ammo Box Holiday Controller (ESP32)

ESP32 3-output NeoPixel holiday lighting controller with a mobile-friendly dark-glass web interface, Alexa (`fauxmoESP`) voice control, and persistent settings (`Preferences`).

## Features
- **3 Independent Display Outputs** (`GPIO 16`, `GPIO 17`, `GPIO 18`)
  - **Output 1:** Candy Canes (`50 LEDs/cane`, `3 pixels/row`, `NEO_GRB + NEO_KHZ800`)
  - **Output 2 & 3:** Reserved placeholders for future displays
- **12 Non-Blocking Candy Cane Sequences:** Candy Stripes, Row Wipe, Twinkle, Theater Chase, Breathing, Candy Comet, Alternating Canes, Sparkle Snowfall, Snow Streaks, Holiday Swirl, Gift Unwrap, and Cane Bursts.
- **Web Interface (`http://ammobox.local:8080`):**
  - Output tabs for all 3 channels
  - Power ON/OFF, Brightness slider (`20–255`), and live **Candy Cane Count (`1–12`)**
  - **All Sequences (Cycle)** mode or lock onto any single sequence
  - **System Health** diagnostics (uptime, heap, RSSI, IP, MAC, Wi-Fi/mDNS/Alexa recoveries)
- **Alexa Control (`port 80`):** Emulates `"Candy Canes"` via `fauxmoESP` for voice ON/OFF and brightness.

## Setup
1. Open `AmmoBox_Holiday_Controller.ino` in Arduino IDE.
2. Install required libraries:
   - `Adafruit NeoPixel`
   - `fauxmoESP` (and `AsyncTCP`)
3. Set `WIFI_SSID` and `WIFI_PASSWORD` at the top of the sketch.
4. Select **ESP32 Dev Module** and upload.
5. Open `http://ammobox.local:8080` or say **"Alexa, discover devices"**.
