WS2811 17-LED — Freeze-Proof Build (Always-On + Mapped + Watchdogs)
--------------------------------------------------------------------
Fix for "music and effects stop":
1) Hardware watchdog (WDT 2s) auto-reboots on MCU hangs.
2) DFPlayer watchdogs:
   - Idle replay: if BUSY idle > 3s, re-issue play.
   - Stuck reset: if BUSY doesn't change at all > 10s, df.reset() + re-init.
3) Onboard liveness blink (D13) shows the sketch is alive.

Keep features:
- Always-on effects (gold 0..9, blue 10..14, lightning 15..16).
- REVERSE_STRIP mapping (flip to false if your data enters the first LED end).
- BUSY pin on D2 with debounce + finish guards.
- NEO_RGB color order (switch to NEO_GRB if yellow looks green).

Hardware tips:
- Solid 5 V (≥2 A), 1000 µF cap at strip input; star-ground wiring.
- 330–470 Ω on DIN, common GND, short ground leads.
- Good SD card (FAT32). Some cheap cards hang DFPlayer.
- If issues persist, move DF serial to AltSoftSerial (pins 8/9) or use hardware Serial.
