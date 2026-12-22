WS2811 17-LED + DFPlayer — MAPPED build (fixes flipped segments)
------------------------------------------------------------------
Symptoms fixed:
- First few LEDs showing the blue/twinkle effect instead of gold.
- Last LEDs stuck blue and no lightning.
Cause: strip was wired from the opposite end (indexes reversed).

What changed:
- Added REVERSE_STRIP mapping. Logical zones are always:
  0..9  = gold effect
  10..14 = blue zone
  15..16 = lightning (always on)
- The code maps these LOGICAL indices to the correct PHYSICAL pixel order.

How to use:
1) If your data wire feeds the "last" end of the strip, leave REVERSE_STRIP = true.
   If you later flip the strip direction, set REVERSE_STRIP = false.
2) If gold looks greenish, change NEO_RGB to NEO_GRB in the NeoPixel constructor.
3) Optional: set SELF_TEST_MS to 1500 to flash R→G→B on boot for a quick color check.

Other notes:
- BUSY pin = D2 (LOW=playing), robust guards to avoid false restarts.
- Lightning on the last two logical pixels runs all the time.
