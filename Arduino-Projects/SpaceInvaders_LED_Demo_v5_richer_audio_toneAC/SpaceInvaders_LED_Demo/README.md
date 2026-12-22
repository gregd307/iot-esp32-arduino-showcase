# Space Invaders LED Demo v5 (toneAC, richer audio, higher hit odds)

**What changed**
- **toneAC** only (balanced square wave on pins **9 & 10**), louder & closer to arcade
- **More elaborate sound**: 8‑note **start melody**, longer **win/lose** melodies, expressive march thuds
- **Higher chance the gun is hit**: checks more often (`enemyCheckEveryN=4`), 1‑in‑3 random when aligned
- **Red/Green fix**: pixel order set to **NEO_RGB** (was NEO_GRB). If colors look wrong, adjust `#define PIXEL_ORDER`.

**Core rules**
- Invaders (green) live in rows 0..2 and **pause on bounce** at edges
- Gun (white) on row 4 auto-pans (slower), missile flashes **row 3** in gun’s column
- Gun has 3 lives; lose on 3 hits → board flashes green; win when all invaders are gone → board flashes white

**Wiring (toneAC)**
- **Speaker** between **D9** and **D10** (no GND)
- **NeoPixel DIN** on **D6**, +5 V & GND shared; 330–470 Ω data resistor, 1000 µF across +5/GND at strip start

**Tune it**
- Make it even riskier: lower `enemyHitChance` (e.g., 2) or `enemyCheckEveryN` (e.g., 3)
- Slower/faster gun: change `gunSpeedN`
- Colors look swapped? Switch `PIXEL_ORDER` between `NEO_RGB` and `NEO_GRB`
