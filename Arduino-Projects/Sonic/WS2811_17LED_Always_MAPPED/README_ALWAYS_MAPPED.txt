WS2811 17-LED — ALWAYS-ON + MAPPED + Looping Fix
----------------------------------------------------
• Effects run ALL the time (gold, blue, lightning) — not gated on music.
• REVERSE_STRIP mapping is back (and used everywhere via PIX()).
• BUSY pin on D2 with robust guards; idle watchdog restarts playback if idle > 3s.

Edit these if needed:
- REVERSE_STRIP (true if data feeds the far end; false if it feeds the first LED)
- NEO_RGB → NEO_GRB if yellow looks green
- LAST_TRACK to match your highest file number in /01

Boot check (2s):
- Shows zones so you can confirm mapping:
  gold on 0..9 (amber), blue on 10..14 (dim blue), lightning on 15..16 (dim white).
