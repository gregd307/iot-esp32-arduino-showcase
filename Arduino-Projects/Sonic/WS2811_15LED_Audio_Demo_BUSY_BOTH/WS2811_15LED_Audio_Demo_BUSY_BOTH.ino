#include <Adafruit_NeoPixel.h>
#include <SoftwareSerial.h>
#include "DFRobotDFPlayerMini.h"

// ================= LED CONFIG =================
#define LED_PIN          6
#define NUM_LEDS         15
#define ACTIVE_LEDS      10          // 0..9 = gold zone

Adafruit_NeoPixel strip(NUM_LEDS, LED_PIN, NEO_GRB + NEO_KHZ800);

// Colors
const uint8_t GOLD_R = 255, GOLD_G = 180, GOLD_B = 20;
const uint8_t BLUE_R =  20,  BLUE_G =  60, BLUE_B = 255;

// Brightness
const uint8_t BG_BRIGHTNESS    = 60;    // gold background 0..9 (always on when rendering)
const uint8_t PULSE_MIN_BRIGHT = 60;    // LED 0 pulse min
const uint8_t PULSE_MAX_BRIGHT = 255;   // pulse / run brightness

// Phase A (accelerating pulse at LED 0)
const uint16_t START_PERIOD_MS  = 800;
const uint16_t END_PERIOD_MS    = 120;
const uint8_t  PULSE_STEPS      = 9;

// Phase B (run down 1→9)
const uint16_t RUN_STEP_MS      = 70;   // dwell per LED (lower = faster)

// Trail for Phase B
const uint16_t TRAIL_FADE_MS    = 400;  // longer = longer tail
uint8_t  trailLevel[ACTIVE_LEDS] = {0};
uint32_t lastTrailUpdateMs = 0;

// Blue breathing + twinkle (LEDs 10..14)
const uint8_t  BREATH_MIN       = 10;
const uint8_t  BREATH_MAX       = 140;
const uint16_t BREATH_PERIOD_MS = 2400;

const uint8_t  BLINK_LEVEL      = 255;
const uint16_t BLINK_MIN_MS     = 90;
const uint16_t BLINK_MAX_MS     = 180;
const uint16_t BLINK_GAP_MIN_MS = 800;
const uint16_t BLINK_GAP_MAX_MS = 5000;

// Blue floor (always-on minimum)
const uint8_t  BLUE_BG_FLOOR    = 12;

// Animate only when music is playing
const bool ANIMATE_ONLY_WHEN_PLAYING = true;

// LED state
enum Mode { ACCEL_PULSE, RUN_DOWN };
Mode mode = ACCEL_PULSE;

uint8_t  pulseStep    = 0;
uint32_t pulseStartMs = 0;

uint8_t  runIndex     = 1;        // 1..9
uint32_t nextRunStep  = 0;

struct BlueState {
  float    phase;       // 0..1 breathing offset
  bool     blinkActive;
  uint32_t blinkEndAt;
  uint32_t nextBlinkAt;
} blue[NUM_LEDS - ACTIVE_LEDS];

static inline uint32_t scaledColor(uint8_t r, uint8_t g, uint8_t b, uint8_t scale) {
  uint16_t R = (uint16_t)r * scale / 255;
  uint16_t G = (uint16_t)g * scale / 255;
  uint16_t B = (uint16_t)b * scale / 255;
  return strip.gamma32(strip.Color(R, G, B));
}

static inline uint16_t pulsePeriodForStep(uint8_t step) {
  if (PULSE_STEPS <= 1) return END_PERIOD_MS;
  uint16_t span = START_PERIOD_MS - END_PERIOD_MS;
  uint16_t stepDrop = span / (PULSE_STEPS - 1);
  uint16_t p = START_PERIOD_MS - (uint16_t)step * stepDrop;
  return (p < END_PERIOD_MS) ? END_PERIOD_MS : p;
}

static inline uint32_t randBetween(uint16_t lo, uint16_t hi) {
  return lo + (uint32_t)random(hi - lo + 1);
}

void fadeTrail(uint32_t now) {
  uint32_t dt = now - lastTrailUpdateMs;
  if (!dt) return;
  uint16_t dec = (uint16_t)((255UL * dt) / TRAIL_FADE_MS);
  if (dec) {
    for (uint8_t i = 0; i < ACTIVE_LEDS; i++) {
      trailLevel[i] = (trailLevel[i] > dec) ? (trailLevel[i] - dec) : 0;
    }
    lastTrailUpdateMs = now;
  }
}

// Clean restart of the LED animation sequence
void resetSequence(uint32_t now) {
  mode = ACCEL_PULSE;
  pulseStep = 0;
  pulseStartMs = now;
  runIndex = 1;
  for (uint8_t i = 0; i < ACTIVE_LEDS; i++) trailLevel[i] = 0;
}

// ================= AUDIO CONFIG (BUSY pin) =================
const uint8_t DF_RX = 10;   // Nano RX  <- DF TX
const uint8_t DF_TX = 11;   // Nano TX  -> DF RX (use ~1k in series)
const uint8_t BUSY_PIN = 2; // DFPlayer BUSY (LOW=playing, HIGH=idle)

SoftwareSerial dfSerial(DF_RX, DF_TX);
DFRobotDFPlayerMini df;

const uint8_t FOLDER_NUM   = 1;   // "01"
const uint8_t FIRST_TRACK  = 1;   // 001.xxx
const uint8_t LAST_TRACK   = 2;   // set to highest track number
const uint8_t START_VOLUME = 25;  // 0..30

uint8_t currentTrack = FIRST_TRACK;
bool    dfReady = false;

// BUSY edge tracking
bool     busyPrev = true;         // HIGH = idle (INPUT_PULLUP default)
uint32_t busyChangeAt = 0;        // debounce
const uint16_t BUSY_DEBOUNCE_MS = 20;

void playCurrent() { df.playFolder(FOLDER_NUM, currentTrack); }
void nextTrackLooping() {
  currentTrack = (currentTrack >= LAST_TRACK) ? FIRST_TRACK : (currentTrack + 1);
  playCurrent();
}

bool initDF() {
  dfSerial.begin(9600);
  delay(800);                       // allow module to boot
  if (!df.begin(dfSerial)) return false;

  df.setTimeOut(1000);
  df.outputDevice(DFPLAYER_DEVICE_SD); // ensure SD
  df.volume(START_VOLUME);
  df.EQ(DFPLAYER_EQ_NORMAL);

  delay(200);
  currentTrack = FIRST_TRACK;
  playCurrent();
  return true;
}

inline bool isPlaying() {
  return (digitalRead(BUSY_PIN) == LOW); // LOW=playing
}

// ================= SETUP =================
void setup() {
  // LEDs
  strip.begin();
  strip.show();
  randomSeed(analogRead(A0));

  uint32_t now = millis();
  resetSequence(now);
  lastTrailUpdateMs = now;

  for (uint8_t i = 0; i < (NUM_LEDS - ACTIVE_LEDS); i++) {
    blue[i].phase = (i / 5.0f);
    blue[i].blinkActive = false;
    blue[i].blinkEndAt = 0;
    blue[i].nextBlinkAt = now + randBetween(BLINK_GAP_MIN_MS, BLINK_GAP_MAX_MS);
  }

  // Audio + BUSY pin
  pinMode(BUSY_PIN, INPUT_PULLUP);   // BUSY: LOW=playing, HIGH=idle
  busyPrev = digitalRead(BUSY_PIN);
  dfReady = initDF();                // start audio (if SD/module OK)
}

// ================= LOOP =================
void loop() {
  uint32_t now = millis();

  // ---- AUDIO via BUSY pin ----
  if (!dfReady) {
    static uint32_t lastTry = 0;
    if (now - lastTry > 2000) { lastTry = now; dfReady = initDF(); }
  } else {
    bool busyNow = digitalRead(BUSY_PIN);  // LOW=playing, HIGH=idle
    if (busyNow != busyPrev) {
      if (now - busyChangeAt > BUSY_DEBOUNCE_MS) {
        busyChangeAt = now;
        // detect idle->playing to restart LED sequence fresh
        if (busyPrev == HIGH && busyNow == LOW) {
          resetSequence(now);
        }
        busyPrev = busyNow;
        if (busyNow == HIGH) { // rising edge: finished
          nextTrackLooping();
        }
      }
    }
  }

  // ---- LED UPDATE (both effects only when playing) ----
  static bool wasPlaying = false;
  bool playing = (!ANIMATE_ONLY_WHEN_PLAYING) || (dfReady && isPlaying());
  if (playing && !wasPlaying) { resetSequence(now); } // resumes cleanly when music starts
  wasPlaying = playing;

  if (playing) {
    // GOLD pulse/run repeats during the song
    fadeTrail(now);

    uint8_t brightIndex = 0;
    uint8_t brightLevel = PULSE_MAX_BRIGHT;

    if (mode == ACCEL_PULSE) {
      uint16_t period = pulsePeriodForStep(pulseStep);
      float t = (now - pulseStartMs) / (float)period;
      if (t >= 1.0f) {
        pulseStartMs += period;
        if (++pulseStep >= PULSE_STEPS) {
          mode = RUN_DOWN;
          runIndex = 1;
          nextRunStep = now + RUN_STEP_MS;
        }
        period = pulsePeriodForStep(pulseStep < PULSE_STEPS ? pulseStep : (PULSE_STEPS - 1));
        t = (now - pulseStartMs) / (float)period;
      }
      float wave = 0.5f - 0.5f * cosf(2.0f * PI * (t - floorf(t))); // 0..1..0
      brightIndex = 0;
      brightLevel = PULSE_MIN_BRIGHT + (uint8_t)((PULSE_MAX_BRIGHT - PULSE_MIN_BRIGHT) * wave);

    } else { // RUN_DOWN
      brightIndex = runIndex;
      brightLevel = PULSE_MAX_BRIGHT;
      trailLevel[brightIndex] = 255;
      if (now >= nextRunStep) {
        nextRunStep += RUN_STEP_MS;
        if (++runIndex >= ACTIVE_LEDS) {
          // immediately restart the sequence so it repeats DURING the song
          resetSequence(now);
        }
      }
    }

    // Render gold 0..9
    for (uint8_t i = 0; i < ACTIVE_LEDS; i++) {
      uint8_t level = BG_BRIGHTNESS;
      if (trailLevel[i] > level) level = trailLevel[i];
      if (i == brightIndex && brightLevel > level) level = brightLevel;
      strip.setPixelColor(i, scaledColor(GOLD_R, GOLD_G, GOLD_B, level));
    }

    // BLUE: breathe + twinkles only while playing
    for (uint8_t k = 0; k < (NUM_LEDS - ACTIVE_LEDS); k++) {
      uint8_t idx = ACTIVE_LEDS + k;

      if (!blue[k].blinkActive && now >= blue[k].nextBlinkAt) {
        blue[k].blinkActive = true;
        blue[k].blinkEndAt  = now + randBetween(BLINK_MIN_MS, BLINK_MAX_MS);
      }
      if (blue[k].blinkActive && now >= blue[k].blinkEndAt) {
        blue[k].blinkActive = false;
        blue[k].nextBlinkAt = now + randBetween(BLINK_GAP_MIN_MS, BLINK_GAP_MAX_MS);
      }

      float tb = fmodf(((now % (uint32_t)BREATH_PERIOD_MS) / (float)BREATH_PERIOD_MS) + blue[k].phase, 1.0f);
      float bwave = 0.5f - 0.5f * cosf(2.0f * PI * tb);
      uint8_t breathLevel = BREATH_MIN + (uint8_t)((BREATH_MAX - BREATH_MIN) * bwave);

      uint8_t level = blue[k].blinkActive ? BLINK_LEVEL
                      : (breathLevel < BLUE_BG_FLOOR ? BLUE_BG_FLOOR : breathLevel);
      strip.setPixelColor(idx, scaledColor(BLUE_R, BLUE_G, BLUE_B, level));
    }

  } else {
    // ---- NOT PLAYING: hold calm floors only ----
    for (uint8_t i = 0; i < ACTIVE_LEDS; i++) {
      strip.setPixelColor(i, scaledColor(GOLD_R, GOLD_G, GOLD_B, BG_BRIGHTNESS));
    }
    for (uint8_t k = 0; k < (NUM_LEDS - ACTIVE_LEDS); k++) {
      uint8_t idx = ACTIVE_LEDS + k;
      strip.setPixelColor(idx, scaledColor(BLUE_R, BLUE_G, BLUE_B, BLUE_BG_FLOOR));
    }
  }

  strip.show();
  delay(1);
}
