WS2811 17-LED — Always-On Effects + Reliable Looping
-------------------------------------------------------
This build:
- Runs ALL effects all the time (gold, blue, lightning) — no gating on music.
- Keeps BUSY pin on D2 and robust guards, plus an idle watchdog that replays if idle > 3s.
- Direction mapping: REVERSE_STRIP = true (flip if your data enters the other end).

If music stops looping:
- FINISH_VALID_MS: raise to 2000–2500 if a track ends but doesn’t advance.
- REPLAY_GUARD_MS: keep ~1000–1500 to avoid rapid restarts.
- Ensure LAST_TRACK matches your highest file number in /01 (e.g., 3 for 001..003).

Color order:
- If yellow looks green, change NEO_RGB → NEO_GRB in the NeoPixel constructor.

Zones (logical indices):
- 0..9  = gold pulse/run with trail
- 10..14 = blue breathe + twinkles
- 15..16 = lightning bursts (always on)
