WS2811 + DFPlayer — FINAL ROBUST PACK (BUSY=D2, RGB order)
--------------------------------------------------------------
What you get:
- WS2811_15LED_Audio_Demo_ROBUST_FINAL.ino  — hardened BUSY logic, both effects while playing.
- wiring_diagram_final.png                  — shows Nano, DFPlayer, LEDs, BUSY on D2.
- Tips to fix color order, bounce, and restarts.

Quick setup:
1) Wire: D6→DIN (330–470Ω), D11→DF RX (~1k), D10←DF TX, BUSY→D2 (INPUT_PULLUP), common GND, solid 5V.
2) SD: /01/001.mp3, /01/002.mp3, ... up to LAST_TRACK. FAT32.
3) In sketch: set LAST_TRACK to your highest file number, adjust START_VOLUME if needed.
4) If yellow looks wrong: change NEO_RGB to NEO_GRB or other variant in the constructor.

Stability knobs (edit in code if needed):
- BUSY_DEBOUNCE_MS (80 ms default) — raise if you still see bounce.
- FINISH_VALID_MS (1500 ms)        — raise to 2000–2500 ms if tracks restart early.
- REPLAY_GUARD_MS (1000 ms)        — prevents rapid re-plays.

Behavior:
- While BUSY is LOW (playing): Gold pulse→run with trail repeats; blue breath/twinkle repeats.
- While idle: Dim gold/blue floors only.
