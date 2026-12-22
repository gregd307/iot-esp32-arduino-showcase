# Space Invaders LED Demo (5×10 NeoPixel) — v2 (Pause-on-Bounce)

**What’s new in v2**
- **Strict in-bounds movement**: invaders **pause on bounce** at grid edges (never step off 0..COLS-1).
- Missile lights **row 3 only** in the gun’s column for a brief flash, then resolves a random hit in that column.
- Same sounds as before: 4-step march, shot chirp, crunchy hit, start/win/lose cues.

## Quick Params
- Grid: 5 rows × 10 cols (50 pixels, serpentine by default)
- Colors: invaders = green, gun = white, missile = red
- Speeds: tweak `stepDelayMs`, `fireEveryN`, `gunSpeedN`, `invSpeedN`
- Difficulty: `enemyCheckEveryN`, `enemyHitChance`

## Edge Bounce Logic
Bounce is checked **before** shifting. On a bounce tick, direction flips and **no shift occurs** (classic SI feel). See `moveInvaders()`.
