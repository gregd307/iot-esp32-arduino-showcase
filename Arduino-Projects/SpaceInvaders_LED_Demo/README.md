# Space Invaders LED Demo v4 (toneAC)

- Ships slowed (`stepDelayMs = 280`).
- Gun slowed (`gunSpeedN = 3`).
- Invader march tones lowered (80,72,65,60 Hz).
- Uses **toneAC** for audio (balanced square wave on pins 9/10).
- Wiring: connect speaker between Arduino pins **9 and 10** (no GND).
- Invaders pause on bounce, missile flash row 3 only.
- Sounds: march thuds, fire chirp, crunchy hit, start, win, lose.
