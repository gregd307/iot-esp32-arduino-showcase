#include <Adafruit_NeoPixel.h>

// ================= USER SETTINGS =================
#define PIXEL_PIN    6          // Data pin connected to the LED strip
#define NUM_PIXELS   120        // <<< TOTAL NUMBER OF PIXELS AROUND YOUR WINDOWS
#define BRIGHTNESS   150        // 0-255 overall brightness

// =================================================
Adafruit_NeoPixel strip(NUM_PIXELS, PIXEL_PIN, NEO_GRB + NEO_KHZ800);

const uint8_t NUM_SEQUENCES = 12;
uint8_t currentSequence = 0;

// ----------------- Helper Functions -----------------
void showColor(uint32_t c) {
  for (uint16_t i = 0; i < strip.numPixels(); i++) {
    strip.setPixelColor(i, c);
  }
  strip.show();
}

// Wheel function for rainbow effects
uint32_t wheel(byte pos) {
  pos = 255 - pos;
  if (pos < 85) {
    return strip.Color(255 - pos * 3, 0, pos * 3);
  } else if (pos < 170) {
    pos -= 85;
    return strip.Color(0, pos * 3, 255 - pos * 3);
  } else {
    pos -= 170;
    return strip.Color(pos * 3, 255 - pos * 3, 0);
  }
}

void clearStrip() {
  for (uint16_t i = 0; i < strip.numPixels(); i++) {
    strip.setPixelColor(i, 0);
  }
  strip.show();
}

// ================== SEQUENCES ==================
//
// Each sequence is a blocking animation that runs
// for a few seconds, then returns. The main loop
// advances to the next sequence.
// Feel free to tweak durations/delays to taste.
//

// 1) Solid color slow fade through red, green, blue, warm white
void seq0_solidFadeCycle() {
  const uint32_t colors[] = {
    strip.Color(255, 0, 0),      // red
    strip.Color(0, 255, 0),      // green
    strip.Color(0, 0, 255),      // blue
    strip.Color(255, 200, 100)   // warm white-ish
  };
  const uint8_t numColors = sizeof(colors) / sizeof(colors[0]);

  for (uint8_t c = 0; c < numColors; c++) {
    uint32_t color = colors[c];
    // Fade in
    for (uint8_t b = 10; b <= BRIGHTNESS; b += 5) {
      strip.setBrightness(b);
      showColor(color);
      delay(40);
    }
    // Hold
    delay(1000);
    // Fade out
    for (int b = BRIGHTNESS; b >= 10; b -= 5) {
      strip.setBrightness(b);
      showColor(color);
      delay(40);
    }
  }
  strip.setBrightness(BRIGHTNESS);
}

// 2) Color wipe forward (red)
void seq1_colorWipeRed() {
  clearStrip();
  uint32_t color = strip.Color(255, 0, 0);
  for (uint16_t i = 0; i < strip.numPixels(); i++) {
    strip.setPixelColor(i, color);
    strip.show();
    delay(15);
  }
  delay(800);
}

// 3) Color wipe backward (green)
void seq2_colorWipeGreenReverse() {
  clearStrip();
  uint32_t color = strip.Color(0, 255, 0);
  for (int i = strip.numPixels() - 1; i >= 0; i--) {
    strip.setPixelColor(i, color);
    strip.show();
    delay(15);
  }
  delay(800);
}

// 4) Theater chase white on black
void seq3_theaterChaseWhite() {
  uint32_t color = strip.Color(255, 255, 255);
  for (uint8_t cycle = 0; cycle < 30; cycle++) {
    for (uint8_t offset = 0; offset < 3; offset++) {
      for (uint16_t i = 0; i < strip.numPixels(); i++) {
        if ((i + offset) % 3 == 0) {
          strip.setPixelColor(i, color);
        } else {
          strip.setPixelColor(i, 0);
        }
      }
      strip.show();
      delay(80);
    }
  }
}

// 5) Theater chase red/green (festive)
void seq4_theaterChaseRedGreen() {
  uint32_t red   = strip.Color(255, 0, 0);
  uint32_t green = strip.Color(0, 255, 0);

  for (uint8_t cycle = 0; cycle < 30; cycle++) {
    for (uint8_t offset = 0; offset < 3; offset++) {
      for (uint16_t i = 0; i < strip.numPixels(); i++) {
        if ((i + offset) % 3 == 0) {
          strip.setPixelColor(i, (i % 2 == 0) ? red : green);
        } else {
          strip.setPixelColor(i, 0);
        }
      }
      strip.show();
      delay(80);
    }
  }
}

// 6) Rainbow cycle along entire border
void seq5_rainbowCycle() {
  uint16_t cycles = 4;  // how many cycles through rainbow
  for (uint16_t j = 0; j < 256 * cycles; j++) {
    for (uint16_t i = 0; i < strip.numPixels(); i++) {
      strip.setPixelColor(i, wheel(((i * 256 / strip.numPixels()) + j) & 255));
    }
    strip.show();
    delay(15);
  }
}

// 7) Rainbow theater chase
void seq6_rainbowTheaterChase() {
  for (uint16_t j = 0; j < 256; j += 2) {
    for (uint8_t offset = 0; offset < 3; offset++) {
      for (uint16_t i = 0; i < strip.numPixels(); i++) {
        if ((i + offset) % 3 == 0) {
          strip.setPixelColor(i, wheel((i + j) & 255));
        } else {
          strip.setPixelColor(i, 0);
        }
      }
      strip.show();
      delay(60);
    }
  }
}

// 8) Random white twinkles on black
void seq7_twinkleWhite() {
  clearStrip();
  for (uint16_t t = 0; t < 150; t++) {
    // randomly light a few pixels
    for (uint8_t n = 0; n < 5; n++) {
      uint16_t idx = random(strip.numPixels());
      strip.setPixelColor(idx, strip.Color(255, 255, 255));
    }
    strip.show();
    delay(60);

    // fade all pixels down a bit
    for (uint16_t i = 0; i < strip.numPixels(); i++) {
      uint32_t c = strip.getPixelColor(i);
      uint8_t r = (uint8_t)(c >> 16);
      uint8_t g = (uint8_t)(c >> 8);
      uint8_t b = (uint8_t)c;
      r = (r > 10) ? r - 10 : 0;
      g = (g > 10) ? g - 10 : 0;
      b = (b > 10) ? b - 10 : 0;
      strip.setPixelColor(i, strip.Color(r, g, b));
    }
  }
}

// 9) Sparkle on top of a base color (warm white base + bright sparkles)
void seq8_sparkleOnBase() {
  uint32_t baseColor = strip.Color(80, 60, 20);
  uint32_t sparkleColor = strip.Color(255, 255, 200);

  for (uint16_t t = 0; t < 120; t++) {
    // set base
    for (uint16_t i = 0; i < strip.numPixels(); i++) {
      strip.setPixelColor(i, baseColor);
    }
    // a few sparkles
    for (uint8_t n = 0; n < 5; n++) {
      uint16_t idx = random(strip.numPixels());
      strip.setPixelColor(idx, sparkleColor);
    }
    strip.show();
    delay(80);
  }
}

// 10) Larson scanner (Cylon / Knight Rider) in red
void seq9_larsonScanner() {
  uint32_t color = strip.Color(255, 0, 0);
  uint8_t tail = 6; // trail length

  for (uint8_t cycles = 0; cycles < 4; cycles++) {
    // forward
    for (uint16_t pos = 0; pos < strip.numPixels(); pos++) {
      clearStrip();
      for (uint8_t t = 0; t < tail; t++) {
        int16_t idx = pos - t;
        if (idx >= 0 && idx < strip.numPixels()) {
          uint8_t brightness = 255 - (t * (255 / tail));
          strip.setPixelColor(idx, strip.Color(brightness, 0, 0));
        }
      }
      strip.show();
      delay(20);
    }
    // backward
    for (int16_t pos = strip.numPixels() - 1; pos >= 0; pos--) {
      clearStrip();
      for (uint8_t t = 0; t < tail; t++) {
        int16_t idx = pos + t;
        if (idx >= 0 && idx < strip.numPixels()) {
          uint8_t brightness = 255 - (t * (255 / tail));
          strip.setPixelColor(idx, strip.Color(brightness, 0, 0));
        }
      }
      strip.show();
      delay(20);
    }
  }
}

// 11) Gradient breathe between red and green
void seq10_breathingGradient() {
  for (uint8_t cycle = 0; cycle < 6; cycle++) {
    // fade factor 0..255
    for (uint16_t f = 0; f <= 255; f += 5) {
      for (uint16_t i = 0; i < strip.numPixels(); i++) {
        // position-based gradient
        uint16_t pos = (i * 255) / (strip.numPixels() - 1);
        uint8_t mix = (pos + f) & 0xFF;
        // mix red/green based on "mix"
        uint8_t r = (mix < 128) ? 255 : map(mix, 128, 255, 255, 0);
        uint8_t g = (mix < 128) ? map(mix, 0, 127, 0, 255) : 255;
        strip.setPixelColor(i, strip.Color(r, g, 0));
      }
      strip.show();
      delay(25);
    }
  }
}

// 12) Comet tail spinning around border
void seq11_comet() {
  clearStrip();
  uint8_t tail = 10;
  uint32_t headColor = strip.Color(255, 255, 255);

  for (uint16_t loops = 0; loops < strip.numPixels() * 3; loops++) {
    uint16_t headPos = loops % strip.numPixels();
    // dim all pixels
    for (uint16_t i = 0; i < strip.numPixels(); i++) {
      uint32_t c = strip.getPixelColor(i);
      uint8_t r = (uint8_t)(c >> 16);
      uint8_t g = (uint8_t)(c >> 8);
      uint8_t b = (uint8_t)c;
      r = (r > 10) ? r - 10 : 0;
      g = (g > 10) ? g - 10 : 0;
      b = (b > 10) ? b - 10 : 0;
      strip.setPixelColor(i, strip.Color(r, g, b));
    }
    // draw head
    strip.setPixelColor(headPos, headColor);
    strip.show();
    delay(25);
  }
}

// ----------------- Sequence dispatcher -----------------
void runSequence(uint8_t idx) {
  switch (idx) {
    case 0:  seq0_solidFadeCycle();     break;
    case 1:  seq1_colorWipeRed();       break;
    case 2:  seq2_colorWipeGreenReverse(); break;
    case 3:  seq3_theaterChaseWhite();  break;
    case 4:  seq4_theaterChaseRedGreen(); break;
    case 5:  seq5_rainbowCycle();       break;
    case 6:  seq6_rainbowTheaterChase(); break;
    case 7:  seq7_twinkleWhite();       break;
    case 8:  seq8_sparkleOnBase();      break;
    case 9:  seq9_larsonScanner();      break;
    case 10: seq10_breathingGradient(); break;
    case 11: seq11_comet();             break;
    default: showColor(strip.Color(0, 0, 0)); delay(1000); break;
  }
}

// ================== SETUP & LOOP ==================
void setup() {
  strip.begin();
  strip.setBrightness(BRIGHTNESS);
  strip.show(); // all off

  randomSeed(analogRead(A0)); // seed for random twinkles
}

void loop() {
  runSequence(currentSequence);
  currentSequence++;
  if (currentSequence >= NUM_SEQUENCES) {
    currentSequence = 0;
  }
}

