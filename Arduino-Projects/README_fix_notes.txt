
Quick debug checklist for reset + FX sound:

RESET (A0, INPUT_PULLUP):
- Button should be NO to GND. Idle reads HIGH (~5V), pressed LOW (~0V).
- This firmware adds stronger debounce and a 30ms hold confirm.

FX Sound Board:
- Common GND with Nano is REQUIRED.
- Files EXACT names:
  T00.WAV (intro), T01.WAV (P1 blip), T02.WAV (P2 bloop),
  T03.WAV (start), T04.WAV (P1 win), T05.WAV (P2 win), T06.WAV (draw).
- Using open‑drain style triggers:
  idle = Arduino pin INPUT (hi‑Z), trigger = OUTPUT LOW 150ms, then INPUT.
- Optional ~1k series resistors Nano→FX pins.
- Watch Serial (9600): 'FX trigger pin X pulsed.' confirms a pulse was sent.

Pins:
- Buttons: D2,D3,D4,D5,D7,D8,D11,D12,A1
- Reset:   A0
- NeoPixel: D6 + 330Ω + 1000µF across LED 5V/GND
- FX Trigs: D9→#0, D10→#1, D13→#2, A2→#3, A3→#4, A4→#5, A5→#6
