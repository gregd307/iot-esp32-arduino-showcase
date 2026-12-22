WS2811 17-LED + DFPlayer — Lightning Build (BUSY=D2)
-------------------------------------------------------
What changed
- NUM_LEDS = 17 (two extra LEDs).
- LEDs 15 & 16 run an always-on lightning effect (random bursts of white flashes).
- LEDs 0–9 (gold pulse/run) and 10–14 (blue breathe/twinkle) behave like before:
  * both repeat while music is playing (BUSY=LOW), calm floors when idle.

Quick setup
1) Wire: D6→DIN (330–470Ω), D11→DF RX (~1k), D10←DF TX, BUSY→D2 (INPUT_PULLUP), common GND, solid 5V.
2) SD: /01/001.mp3, /01/002.mp3, ... up to LAST_TRACK. FAT32.
3) In sketch: set LAST_TRACK to your highest file number, adjust START_VOLUME (0–30).

Notes
- If yellow looks green, change NEO_RGB to NEO_GRB (or try other orders).
- Stability knobs (edit if needed): BUSY_DEBOUNCE_MS, FINISH_VALID_MS, REPLAY_GUARD_MS.
