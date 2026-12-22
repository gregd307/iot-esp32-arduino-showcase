WS2811 + DFPlayer (BUSY) — Both Effects Repeat While Playing
------------------------------------------------------------------
- Uses DFPlayer BUSY pin (LOW=playing) on Arduino D4.
- While music is playing (BUSY=LOW), BOTH effects repeat continuously:
  • GOLD (LED0 pulse accelerate → dot runs 1→9 with trail → restart)
  • BLUE (breathing + random twinkles)
- When idle (BUSY=HIGH), display calm floors only (dim gold + dim blue).

Edit in code:
- LAST_TRACK (highest file number in /01), START_VOLUME
- ANIMATE_ONLY_WHEN_PLAYING (true/false)
- LED pacing: START_PERIOD_MS, END_PERIOD_MS, RUN_STEP_MS, TRAIL_FADE_MS
- Floors: BG_BRIGHTNESS, BLUE_BG_FLOOR
