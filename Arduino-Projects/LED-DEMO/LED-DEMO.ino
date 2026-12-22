#include <Adafruit_NeoPixel.h>

#define LED_PIN     6       // Pin connected to the USC2903 data line
#define LED_COUNT   30      // Number of LEDs in your strip

Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);

void setup() {
  strip.begin();
  strip.show();
  randomSeed(analogRead(A0));
}

void loop() {
  // Continuous test sequence loop
  solidColorTest();
  colorWipe(strip.Color(255, 0, 0), 20);
  colorWipe(strip.Color(0, 255, 0), 20);
  colorWipe(strip.Color(0, 0, 255), 20);
  theaterChase(strip.Color(127, 127, 127), 50);
  theaterChase(strip.Color(127, 0, 0), 50);
  theaterChase(strip.Color(0, 0, 127), 50);
  rainbowCycle(5);
  fireEffectRealistic(3000);       // Fire for 3 sec
  lightningStorm(3000);            // Lightning for 3 sec
  campfireThunderstorm(5000);      // Fire + lightning together for 5 sec
}

// ----- BASIC TESTS -----
void solidColorTest() {
  strip.fill(strip.Color(255, 0, 0)); strip.show(); delay(500);
  strip.fill(strip.Color(0, 255, 0)); strip.show(); delay(500);
  strip.fill(strip.Color(0, 0, 255)); strip.show(); delay(500);
  strip.clear(); strip.show();
}

void colorWipe(uint32_t color, int wait) {
  for (int i = 0; i < strip.numPixels(); i++) {
    strip.setPixelColor(i, color);
    strip.show();
    delay(wait);
  }
}

void theaterChase(uint32_t color, int wait) {
  for (int a = 0; a < 10; a++) {
    for (int b = 0; b < 3; b++) {
      strip.clear();
      for (int c = b; c < strip.numPixels(); c += 3) {
        strip.setPixelColor(c, color);
      }
      strip.show();
      delay(wait);
    }
  }
}

void rainbowCycle(int wait) {
  for (uint16_t j = 0; j < 256 * 2; j++) {
    for (uint16_t i = 0; i < strip.numPixels(); i++) {
      strip.setPixelColor(i, wheel(((i * 256 / strip.numPixels()) + j) & 255));
    }
    strip.show();
    delay(wait);
  }
}

uint32_t wheel(byte wheelPos) {
  wheelPos = 255 - wheelPos;
  if (wheelPos < 85) return strip.Color(255 - wheelPos * 3, 0, wheelPos * 3);
  if (wheelPos < 170) {
    wheelPos -= 85;
    return strip.Color(0, wheelPos * 3, 255 - wheelPos * 3);
  }
  wheelPos -= 170;
  return strip.Color(wheelPos * 3, 255 - wheelPos * 3, 0);
}

// ----- REALISTIC FIRE EFFECT -----
void fireEffectRealistic(unsigned long duration) {
  unsigned long start = millis();
  while (millis() - start < duration) {
    updateFirePixels();
    strip.show();
    delay(random(20, 40));
    shiftEmbersUp();
  }
}

void updateFirePixels() {
  for (int i = 0; i < strip.numPixels(); i++) {
    int flicker = random(180, 255);
    int r = flicker;
    int g = random(flicker / 4, flicker / 2);
    int b = 0;
    if (random(0, 50) == 0) { // Ember
      r = 255; g = 80; b = 10;
    }
    strip.setPixelColor(i, r, g, b);
  }
}

void shiftEmbersUp() {
  for (int i = strip.numPixels() - 1; i > 0; i--) {
    strip.setPixelColor(i, strip.getPixelColor(i - 1));
  }
}

// ----- REALISTIC LIGHTNING STORM -----
void lightningStorm(unsigned long duration) {
  unsigned long start = millis();
  while (millis() - start < duration) {
    if (random(0, 15) > 12) {
      int strikes = random(2, 5);
      for (int s = 0; s < strikes; s++) {
        int brightness = random(180, 255);
        strip.fill(strip.Color(brightness, brightness, brightness));
        strip.show();
        delay(random(20, 80));
        strip.clear();
        strip.show();
        delay(random(30, 120));
      }
      for (int fade = 100; fade >= 0; fade -= 10) {
        strip.fill(strip.Color(fade, fade, fade));
        strip.show();
        delay(30);
      }
    }
    delay(random(200, 500));
  }
}

// ----- COMBINED CAMPFIRE + LIGHTNING -----
void campfireThunderstorm(unsigned long duration) {
  unsigned long start = millis();
  while (millis() - start < duration) {
    // Update fire flicker
    updateFirePixels();
    strip.show();
    delay(random(20, 40));
    shiftEmbersUp();

    // Occasionally trigger lightning without clearing fire
    if (random(0, 50) == 0) { 
      int strikes = random(2, 4);
      for (int s = 0; s < strikes; s++) {
        int brightness = random(200, 255);
        for (int i = 0; i < strip.numPixels(); i++) {
          // Blend lightning with current fire color
          uint32_t fireColor = strip.getPixelColor(i);
          uint8_t r = min(255, (fireColor >> 16 & 0xFF) + brightness);
          uint8_t g = min(255, (fireColor >> 8 & 0xFF) + brightness);
          uint8_t b = min(255, (fireColor & 0xFF) + brightness);
          strip.setPixelColor(i, r, g, b);
        }
        strip.show();
        delay(random(20, 80));

        // Restore fire immediately after flash
        updateFirePixels();
        strip.show();
        delay(random(30, 120));
      }
    }
  }
}

