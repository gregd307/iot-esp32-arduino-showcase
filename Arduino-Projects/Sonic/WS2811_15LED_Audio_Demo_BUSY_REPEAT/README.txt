WS2811 + DFPlayer (BUSY) — Repeat Effects During Song
--------------------------------------------------------
- Uses DFPlayer BUSY pin (LOW=playing) on Arduino D4.
- While BUSY is LOW (track playing), the LED sequence loops continuously:
  LED0 pulse-accelerate → dot runs 1→9 with trail → immediately restarts.
- If not playing, the gold background stays on (blue section still breathes/twinkles).

Edit in code:
- LAST_TRACK (highest file number in /01)
- START_VOLUME (0–30)
- ANIMATE_ONLY_WHEN_PLAYING (true/false)
- LED pacing: RUN_STEP_MS, TRAIL_FADE_MS, BG_BRIGHTNESS, BLUE_BG_FLOOR.
