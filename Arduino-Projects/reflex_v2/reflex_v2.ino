#include <Adafruit_NeoPixel.h>
#include <toneAC.h>  // Uses pins 9 & 10 on Arduino Nano/Uno (Timer1)

#define LED_PIN      6          // NeoPixel data pin
#define NUM_LEDS     5        // Single column height
#define BUTTON_PIN   2          // Momentary button to "stop"
#define COLOR_ORDER  NEO_RGB    // Fix: red was showing green on your strip

Adafruit_NeoPixel strip(NUM_LEDS, LED_PIN, COLOR_ORDER + NEO_KHZ800);

// ------------ Game State ------------
bool gameActive      = false;
int  currentLED      = 4;        // logical index: 0 = bottom, NUM_LEDS-1 = top
int  direction       = +1;       // +1 going up, -1 going down
unsigned long lastStepMs = 0;

unsigned long moveInterval = 200; // starting ms per step (speeds up on wins)
const unsigned long minInterval = 60;
const unsigned long speedGain   = 20;

// ------------ Color Helpers ------------
uint32_t COL_BLUE()  { return strip.Color(0, 0, 255); }
uint32_t COL_GREEN() { return strip.Color(0, 255, 0); }
uint32_t COL_RED()   { return strip.Color(255, 0, 0); }
uint32_t COL_WHITE() { return strip.Color(255, 255, 255); }

// Map logical index (0 = bottom) to physical index (reversed so top/bottom swap)
int physIndex(int logical) {
  return (NUM_LEDS - 1) - logical;
}

// Draw a single pixel at logical index
void drawAt(int logical, uint32_t color) {
  strip.clear();
  strip.setPixelColor(physIndex(logical), color);
  strip.show();
}

// Quick tick rhythm using toneAC (volume 10..100 typical). Duration is blocking.
void tickUp(int pos) {
  // Ascending pitch as we go up
  int freq = 500 + pos * 60;       // tweak to taste
  toneAC(freq, 10, 20);            // (frequency, volume, duration_ms)
}

void tickDown(int pos) {
  // Descending pitch as we go down
  int freq = 1200 - pos * 60;      // tweak to taste
  if (freq < 200) freq = 200;
  toneAC(freq, 10, 20);
}

// ------------- Effects -------------
void winChime() {
  // Simple rising triad
  toneAC(900, 12, 120); delay(130);
  toneAC(1200, 12, 140); delay(150);
  toneAC(1600, 12, 200); delay(220);
}

void loseChime() {
  // Slow descending tones
  toneAC(700, 12, 220); delay(240);
  toneAC(450, 12, 220); delay(240);
  toneAC(250, 12, 300); delay(320);
}

void flashAll(uint32_t color, int times=3, int onMs=140, int offMs=120) {
  for (int i = 0; i < times; i++) {
    strip.fill(color);
    strip.show();
    toneAC(1400, 10, onMs);  // tiny sparkle on flash
    delay(onMs);
    strip.clear(); strip.show();
    delay(offMs);
  }
}

void dropAnimation() {
  // Drop from top to bottom with a “woomp” glide
  for (int i = NUM_LEDS - 1; i >= 0; i--) {
    drawAt(i, COL_RED());
    int freq = 300 + (NUM_LEDS - 1 - i) * 35; // glide down
    toneAC(freq, 10, 40);
    delay(55);
  }
}

// ------------- Core Game -------------
void startRound() {
  strip.clear(); strip.show();
  currentLED = 0;       // start at bottom
  direction  = +1;      // begin moving upwards
  drawAt(currentLED, COL_BLUE());
  tickUp(currentLED);   // first cue
  lastStepMs = millis();
  gameActive = true;
}

void stepLight() {
  // advance one step in current direction, bounce at ends
  int next = currentLED + direction;

  if (next >= NUM_LEDS) {
    // bounced at top: reverse to down and clamp to top
    direction = -1;
    next = NUM_LEDS - 2; // step down one so it visibly changes next step
  } else if (next < 0) {
    // bounced at bottom: reverse to up and clamp
    direction = +1;
    next = 1;            // step up one
  }

  currentLED = next;
  drawAt(currentLED, COL_BLUE());

  // Rhythm per direction
  if (direction > 0) {
    tickUp(currentLED);   // going up
  } else {
    tickDown(currentLED); // going down
  }
}

void handleWin() {
  gameActive = false;
  winChime();
  flashAll(COL_GREEN(), 3, 160, 120);

  // Speed up next round
  if (moveInterval > minInterval) {
    moveInterval = (moveInterval - speedGain > minInterval) ?
                    (moveInterval - speedGain) : minInterval;
  }
}

void handleLoss() {
  gameActive = false;
  // Reset speed
  moveInterval = 200;
  loseChime();
  dropAnimation();
}

void setup() {
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  strip.begin();
  strip.show();
  randomSeed(analogRead(A0));

  // Tiny start flourish (non-blocking feel)
  toneAC(600, 12, 120); delay(140);
  toneAC(800, 12, 120); delay(140);
  toneAC(1000, 12, 120); delay(140);
}

void loop() {
  if (!gameActive) {
    startRound();
  }

  // Movement timing
  if (gameActive && (millis() - lastStepMs >= moveInterval)) {
    lastStepMs = millis();
    stepLight();
  }

  // Button: active low (INPUT_PULLUP)
  if (gameActive && digitalRead(BUTTON_PIN) == LOW) {
    // Success only if we're precisely at the top LED
    if (currentLED == NUM_LEDS - 1) {
      handleWin();
    } else {
      handleLoss();
    }
    delay(250); // crude debounce & effect settle
  }
}

