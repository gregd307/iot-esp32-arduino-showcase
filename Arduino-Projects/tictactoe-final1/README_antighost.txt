Anti-ghosting build (ACT disabled)
-----------------------------------
What changed in code:
- One-at-a-time input policy: while one square is being pressed, others are ignored.
- Press validation window (40ms): the same single button must stay down for the entire window.
- Cooldown (120ms) across all buttons after a valid press to avoid double-pressing.
- Stronger software debounce.

Hardware tips to eliminate ghosting:
1) Wire each arcade button as a simple SPST to its own Nano pin with INPUT_PULLUP; the other side goes to GND.
2) If your arcade buttons have internal LEDs, keep the LED ground separate from the switch ground, or add a series diode in the switch line.
3) Star ground: run a heavier common GND back to the Nano for buttons; avoid daisy-chaining long grounds across LED power and buttons.
4) Add 0.1µF ceramic from each button pin to GND (near the Nano) and optionally 100–330Ω series between pin and switch to tame EMI.
5) Keep NeoPixel power wiring short and add a 1000µF capacitor across 5V/GND at the LED strip; 330Ω in series with DIN.
