#include <Adafruit_NeoPixel.h>

// =========================
// USER CONFIGURATION
// =========================
#define DATA_PIN        6          // Pin connected to the data-in of the first candy cane
#define NUM_CANES       3          // <--- Change this to how many candy canes you chain together
#define LEDS_PER_CANE   50         // Number of pixels in ONE candy cane
#define ROW_WIDTH       3          // "Rows" are groups of 3 pixels spanning the cane

#define BRIGHTNESS      200        // 0–255
#define ANIMATION_DELAY 40         // Base delay in ms for animations

// =========================
// GLOBALS
// =========================
const uint16_t TOTAL_LEDS = NUM_CANES * LEDS_PER_CANE;

Adafruit_NeoPixel strip(TOTAL_LEDS, DATA_PIN, NEO_GRB + NEO_KHZ800);

// Predefined colors
uint32_t COLOR_RED;
uint32_t COLOR_GREEN;
uint32_t COLOR_WHITE;
uint32_t COLOR_OFF;

// =========================
// HELPER FUNCTIONS
// =========================

// Convert (cane index, pixel index within cane) to global strip index
uint16_t canePixelIndex(uint8_t cane, uint16_t pixelInCane) {
  return cane * LEDS_PER_CANE + pixelInCane;
}

// Set a "row" of 3 pixels inside a cane (row 0..)
void setRowColor(uint8_t cane, uint8_t row, uint32_t color) {
  uint16_t basePixelInCane = row * ROW_WIDTH;  // first pixel of this row within the cane

  for (uint8_t i = 0; i < ROW_WIDTH; i++) {
    uint16_t pixelInCane = basePixelInCane + i;
    if (pixelInCane >= LEDS_PER_CANE) break;   // in case 50 isn't perfectly divisible by 3
    uint16_t idx = canePixelIndex(cane, pixelInCane);
    strip.setPixelColor(idx, color);
  }
}

// Fill an entire single cane with one color
void fillCane(uint8_t cane, uint32_t color) {
  uint16_t start = cane * LEDS_PER_CANE;
  for (uint16_t i = 0; i < LEDS_PER_CANE; i++) {
    strip.setPixelColor(start + i, color);
  }
}

// Clear all pixels
void clearStrip() {
  for (uint16_t i = 0; i < TOTAL_LEDS; i++) {
    strip.setPixelColor(i, COLOR_OFF);
  }
  strip.show();
}

// =========================
// PATTERN 1: Classic Candy-Cane Stripes
// Red/white diagonal stripes moving along the cane(s)
// =========================
void patternCandyStripes(uint16_t cycles = 60) {
  for (uint16_t shift = 0; shift < cycles; shift++) {
    for (uint8_t cane = 0; cane < NUM_CANES; cane++) {
      for (uint16_t p = 0; p < LEDS_PER_CANE; p++) {
        uint16_t globalIdx = canePixelIndex(cane, p);
        // Simple repeating pattern with offset
        uint8_t stripe = (p + shift) % 4;
        if (stripe == 0 || stripe == 1) {
          strip.setPixelColor(globalIdx, COLOR_RED);
        } else {
          strip.setPixelColor(globalIdx, COLOR_WHITE);
        }
      }
    }
    strip.show();
    delay(ANIMATION_DELAY);
  }
}

// =========================
 // PATTERN 2: Row Wipe Up Each Cane (R->G->W)
// =========================
void patternRowWipe(uint8_t repeats = 2) {
  uint8_t rowsPerCane = (LEDS_PER_CANE + ROW_WIDTH - 1) / ROW_WIDTH; // ceil(50/3)

  for (uint8_t r = 0; r < repeats; r++) {
    // Each pass uses a different color order: R -> G -> W
    uint32_t stepColors[3] = { COLOR_RED, COLOR_GREEN, COLOR_WHITE };
    for (uint8_t cIndex = 0; cIndex < 3; cIndex++) {
      clearStrip();
      for (uint8_t row = 0; row < rowsPerCane; row++) {
        for (uint8_t cane = 0; cane < NUM_CANES; cane++) {
          // Color up to this row
          for (uint8_t rr = 0; rr <= row; rr++) {
            setRowColor(cane, rr, stepColors[cIndex]);
          }
        }
        strip.show();
        delay(ANIMATION_DELAY * 2);
      }
    }
  }
}

// =========================
// PATTERN 3: Twinkling Lights (random red/green/white)
// =========================
void patternTwinkle(uint16_t steps = 120) {
  for (uint16_t i = 0; i < steps; i++) {
    // Fade everything slightly toward black
    for (uint16_t p = 0; p < TOTAL_LEDS; p++) {
      uint32_t c = strip.getPixelColor(p);
      uint8_t r = (uint8_t)(c >> 16);
      uint8_t g = (uint8_t)(c >> 8);
      uint8_t b = (uint8_t)(c);
      r = (r * 3) / 4;
      g = (g * 3) / 4;
      b = (b * 3) / 4;
      strip.setPixelColor(p, r, g, b);
    }

    // Light up a few new random pixels
    for (uint8_t j = 0; j < 5; j++) {
      uint16_t idx = random(TOTAL_LEDS);
      uint8_t choice = random(3);
      uint32_t color = (choice == 0) ? COLOR_RED : (choice == 1) ? COLOR_GREEN : COLOR_WHITE;
      strip.setPixelColor(idx, color);
    }

    strip.show();
    delay(ANIMATION_DELAY);
  }
}

// =========================
// PATTERN 4: Theater Chase Stripes
// =========================
void patternTheaterChase(uint16_t cycles = 40) {
  for (uint8_t offset = 0; offset < 3; offset++) {
    for (uint16_t c = 0; c < cycles; c++) {
      for (uint16_t p = 0; p < TOTAL_LEDS; p++) {
        if ((p + offset + c) % 3 == 0) {
          // Cycle through red, green, white based on position
          uint8_t choice = (p / 3) % 3;
          uint32_t color = (choice == 0) ? COLOR_RED : (choice == 1) ? COLOR_GREEN : COLOR_WHITE;
          strip.setPixelColor(p, color);
        } else {
          strip.setPixelColor(p, COLOR_OFF);
        }
      }
      strip.show();
      delay(ANIMATION_DELAY);
    }
  }
}

// =========================
// PATTERN 5: Soft Breathing Glow (full-cane fades through R -> G -> W)
// =========================
void fadeColor(uint32_t color, uint16_t steps, uint16_t holdMs) {
  uint8_t cr = (uint8_t)(color >> 16);
  uint8_t cg = (uint8_t)(color >> 8);
  uint8_t cb = (uint8_t)(color);

  // Fade in
  for (uint16_t i = 0; i <= steps; i++) {
    uint8_t r = (cr * i) / steps;
    uint8_t g = (cg * i) / steps;
    uint8_t b = (cb * i) / steps;
    for (uint16_t p = 0; p < TOTAL_LEDS; p++) {
      strip.setPixelColor(p, r, g, b);
    }
    strip.show();
    delay(ANIMATION_DELAY);
  }

  delay(holdMs);

  // Fade out
  for (int16_t i = steps; i >= 0; i--) {
    uint8_t r = (cr * i) / steps;
    uint8_t g = (cg * i) / steps;
    uint8_t b = (cb * i) / steps;
    for (uint16_t p = 0; p < TOTAL_LEDS; p++) {
      strip.setPixelColor(p, r, g, b);
    }
    strip.show();
    delay(ANIMATION_DELAY);
  }
}

void patternBreathing(uint8_t cycles = 2) {
  for (uint8_t i = 0; i < cycles; i++) {
    fadeColor(COLOR_RED,   60, 300);
    fadeColor(COLOR_GREEN, 60, 300);
    fadeColor(COLOR_WHITE, 60, 300);
  }
}

// =========================
// PATTERN 6: Candy Cane Comet
// White head, red/green fading tail
// =========================
void patternComet(uint16_t cycles = TOTAL_LEDS * 2) {
  const uint8_t tailLength = 10;

  for (uint16_t head = 0; head < cycles; head++) {
    clearStrip(); // Clear background

    for (uint8_t t = 0; t < tailLength; t++) {
      int16_t pos = (int16_t)head - (int16_t)t;
      if (pos < 0) continue;

      uint16_t idx = (uint16_t)pos % TOTAL_LEDS;
      uint8_t brightness = 255 - (t * (255 / tailLength));

      // Fade from red → green along the tail
      uint8_t r = brightness;
      uint8_t g = (brightness * t) / tailLength;
      uint8_t b = 0;

      strip.setPixelColor(idx, strip.Color(r, g, b));
    }

    // Bright white head
    uint16_t headIdx = head % TOTAL_LEDS;
    strip.setPixelColor(headIdx, COLOR_WHITE);

    strip.show();
    delay(ANIMATION_DELAY);
  }
}

// =========================
// PATTERN 7: Alternating Cane Colors
// R -> G -> W per cane, rotating
// =========================
void patternCaneAlternating(uint8_t cycles = 6) {
  uint32_t colors[3] = { COLOR_RED, COLOR_GREEN, COLOR_WHITE };

  for (uint8_t c = 0; c < cycles; c++) {
    for (uint8_t cane = 0; cane < NUM_CANES; cane++) {
      uint32_t color = colors[(c + cane) % 3];
      fillCane(cane, color);
    }
    strip.show();
    delay(700);
  }
}

// =========================
// PATTERN 8: Sparkle Snowfall
// Fading background with bright white "flakes" near the top rows
// =========================
void patternSparkleSnowfall(uint16_t steps = 120) {
  uint8_t rowsPerCane = (LEDS_PER_CANE + ROW_WIDTH - 1) / ROW_WIDTH;

  for (uint16_t s = 0; s < steps; s++) {
    // Fade everything slightly
    for (uint16_t p = 0; p < TOTAL_LEDS; p++) {
      uint32_t c = strip.getPixelColor(p);
      uint8_t r = (uint8_t)(c >> 16);
      uint8_t g = (uint8_t)(c >> 8);
      uint8_t b = (uint8_t)(c);
      r = (r * 7) / 8;
      g = (g * 7) / 8;
      b = (b * 7) / 8;
      strip.setPixelColor(p, r, g, b);
    }

    // Add a little greenish base glow
    for (uint8_t cane = 0; cane < NUM_CANES; cane++) {
      setRowColor(cane, rowsPerCane - 1, COLOR_GREEN);  // bottom row soft green
    }

    // Spawn a few white "flakes" in the top rows
    for (uint8_t i = 0; i < NUM_CANES; i++) {
      uint8_t row = random(0, min((uint8_t)4, rowsPerCane)); // top 4 rows or less
      setRowColor(i, row, COLOR_WHITE);
    }

    strip.show();
    delay(ANIMATION_DELAY);
  }
}

// =========================
// PATTERN 9: Falling Snow Streaks
// White rows falling down with green trailing
// =========================
void patternSnowStreaks(uint8_t cycles = 3) {
  uint8_t rowsPerCane = (LEDS_PER_CANE + ROW_WIDTH - 1) / ROW_WIDTH;

  for (uint8_t c = 0; c < cycles; c++) {
    for (uint8_t row = 0; row < rowsPerCane; row++) {
      clearStrip();
      for (uint8_t cane = 0; cane < NUM_CANES; cane++) {
        // Head of streak
        setRowColor(cane, row, COLOR_WHITE);
        // Trail behind
        if (row > 0) {
          setRowColor(cane, row - 1, COLOR_GREEN);
        }
      }
      strip.show();
      delay(ANIMATION_DELAY * 2);
    }
  }
}

// =========================
// PATTERN 10: Holiday Swirl
// R/G/W stripes "swirl" along each cane with a phase offset per cane
// =========================
void patternHolidaySwirl(uint16_t cycles = 80) {
  for (uint16_t shift = 0; shift < cycles; shift++) {
    for (uint8_t cane = 0; cane < NUM_CANES; cane++) {
      for (uint16_t p = 0; p < LEDS_PER_CANE; p++) {
        uint16_t globalIdx = canePixelIndex(cane, p);
        uint8_t phase = (p + cane * 5 + shift) % 6; // 6-step cycle

        uint32_t color;
        if (phase < 2) {
          color = COLOR_RED;
        } else if (phase < 4) {
          color = COLOR_GREEN;
        } else {
          color = COLOR_WHITE;
        }

        strip.setPixelColor(globalIdx, color);
      }
    }
    strip.show();
    delay(ANIMATION_DELAY);
  }
}

// =========================
// PATTERN 11: Gift Unwrap Wipe
// Start solid red, then wipe to white, then to green, row by row
// =========================
void patternGiftUnwrap(uint8_t holdMs = 400) {
  uint8_t rowsPerCane = (LEDS_PER_CANE + ROW_WIDTH - 1) / ROW_WIDTH;

  // Start all red
  for (uint8_t cane = 0; cane < NUM_CANES; cane++) {
    fillCane(cane, COLOR_RED);
  }
  strip.show();
  delay(holdMs);

  // Wipe to white
  for (uint8_t row = 0; row < rowsPerCane; row++) {
    for (uint8_t cane = 0; cane < NUM_CANES; cane++) {
      setRowColor(cane, row, COLOR_WHITE);
    }
    strip.show();
    delay(ANIMATION_DELAY * 2);
  }
  delay(holdMs);

  // Wipe to green
  for (uint8_t row = 0; row < rowsPerCane; row++) {
    for (uint8_t cane = 0; cane < NUM_CANES; cane++) {
      setRowColor(cane, row, COLOR_GREEN);
    }
    strip.show();
    delay(ANIMATION_DELAY * 2);
  }
  delay(holdMs);
}

// =========================
// PATTERN 12: Cane Bursts
// Random canes "burst" bright, then fade
// =========================
void patternCaneBursts(uint16_t bursts = 20) {
  clearStrip();

  for (uint16_t b = 0; b < bursts; b++) {
    uint8_t cane = random(NUM_CANES);
    uint8_t choice = b % 3;
    uint32_t color = (choice == 0) ? COLOR_RED : (choice == 1) ? COLOR_GREEN : COLOR_WHITE;

    // Burst one cane
    fillCane(cane, color);
    strip.show();
    delay(200);

    // Fade everything down
    for (uint16_t p = 0; p < TOTAL_LEDS; p++) {
      uint32_t c = strip.getPixelColor(p);
      uint8_t r = (uint8_t)(c >> 16);
      uint8_t g = (uint8_t)(c >> 8);
      uint8_t b_ = (uint8_t)(c);
      r = (r * 2) / 3;
      g = (g * 2) / 3;
      b_ = (b_ * 2) / 3;
      strip.setPixelColor(p, r, g, b_);
    }
    strip.show();
    delay(80);
  }
}

// =========================
// SETUP / LOOP
// =========================
void setup() {
  strip.begin();
  strip.setBrightness(BRIGHTNESS);
  strip.show(); // Initialize all pixels to 'off'

  COLOR_RED   = strip.Color(255, 0,   0);
  COLOR_GREEN = strip.Color(0,   255, 0);
  COLOR_WHITE = strip.Color(255, 255, 255);
  COLOR_OFF   = strip.Color(0,   0,   0);

  randomSeed(analogRead(A0)); // some noise for twinkle and random patterns
}

void loop() {
  patternCandyStripes();        // 1
  patternRowWipe();             // 2
  patternTwinkle();             // 3
  patternTheaterChase();        // 4
  patternBreathing();           // 5
  patternComet();               // 6
  patternCaneAlternating();     // 7
  patternSparkleSnowfall();     // 8
  patternSnowStreaks();         // 9
  patternHolidaySwirl();        // 10
  patternGiftUnwrap();          // 11
  patternCaneBursts();          // 12
}

