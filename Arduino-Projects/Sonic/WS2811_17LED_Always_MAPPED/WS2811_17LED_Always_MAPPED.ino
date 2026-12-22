#include <Adafruit_NeoPixel.h>
#include <SoftwareSerial.h>
#include "DFRobotDFPlayerMini.h"
#include <avr/wdt.h>

const unsigned long REBOOT_INTERVAL_MS = 300000UL; // 5 minutes
unsigned long lastRebootMs = 0;

// Call this to force a clean MCU reset
void rebootNow() {
  wdt_enable(WDTO_15MS);     // shortest timeout
  while (1) { }              // let the watchdog fire
}


// ================= LED CONFIG =================
#define LED_PIN          6
#define NUM_LEDS         17        // total pixels
#define GOLD_COUNT       10        // logical 0..9
#define BLUE_COUNT       5         // logical 10..14
#define LIGHTNING_COUNT  2         // logical 15..16

// ---- IMPORTANT ----
// If your data wire enters the *far* end of the strip, set this true to reverse indexes.
const bool REVERSE_STRIP = false;

// If colors look wrong, change NEO_RGB to NEO_GRB/etc.
Adafruit_NeoPixel strip(NUM_LEDS, LED_PIN, NEO_RGB + NEO_KHZ800);

// Colors
const uint8_t GOLD_R = 255, GOLD_G = 180, GOLD_B = 20;
const uint8_t BLUE_R =  20,  BLUE_G =  60, BLUE_B = 255;

// Brightness floors
const uint8_t BG_BRIGHTNESS    = 60;   // gold background
const uint8_t BLUE_BG_FLOOR    = 12;   // blue background

// Gold pulse/run parameters
const uint8_t  PULSE_MIN_BRIGHT = 60;
const uint8_t  PULSE_MAX_BRIGHT = 255;
const uint16_t START_PERIOD_MS  = 800;
const uint16_t END_PERIOD_MS    = 120;
const uint8_t  PULSE_STEPS      = 9;
const uint16_t RUN_STEP_MS      = 70;
const uint16_t TRAIL_FADE_MS    = 400;

uint8_t  trailLevel[GOLD_COUNT] = {0};
uint32_t lastTrailUpdateMs = 0;

// Blue breathing + twinkle
const uint8_t  BREATH_MIN       = 10;
const uint8_t  BREATH_MAX       = 140;
const uint16_t BREATH_PERIOD_MS = 2400;
const uint8_t  BLINK_LEVEL      = 255;
const uint16_t BLINK_MIN_MS     = 90;
const uint16_t BLINK_MAX_MS     = 180;
const uint16_t BLINK_GAP_MIN_MS = 800;
const uint16_t BLINK_GAP_MAX_MS = 5000;

// LED state machine (always running)
enum Mode { ACCEL_PULSE, RUN_DOWN };
Mode mode = ACCEL_PULSE;
uint8_t  pulseStep    = 0;
uint32_t pulseStartMs = 0;
uint8_t  runIndex     = 1;
uint32_t nextRunStep  = 0;

struct BlueState {
  float    phase;
  bool     blinkActive;
  uint32_t blinkEndAt;
  uint32_t nextBlinkAt;
} blue[BLUE_COUNT];

// ---------- Lightning (always on, last two logical LEDs = 15,16) ----------
struct LightningState {
  bool     inBurst;
  uint8_t  flashesLeft;
  uint32_t nextEventAt;
  uint32_t flashEndAt;
  uint8_t  level;          // 0..255
} lightning[LIGHTNING_COUNT];

const uint8_t  L_MIN_LEVEL      = 180;
const uint8_t  L_MAX_LEVEL      = 255;
const uint16_t L_FLASH_MIN_MS   = 30;
const uint16_t L_FLASH_MAX_MS   = 90;
const uint16_t L_IFLASH_GAP_MIN = 20;
const uint16_t L_IFLASH_GAP_MAX = 120;
const uint16_t L_BURST_GAP_MIN  = 1000;
const uint16_t L_BURST_GAP_MAX  = 5000;
const uint8_t  L_FLASHES_MIN    = 2;
const uint8_t  L_FLASHES_MAX    = 5;

// ---------- Mapping & Helpers ----------
static inline uint16_t PIX(uint16_t logicalIdx) {
  return REVERSE_STRIP ? (NUM_LEDS - 1 - logicalIdx) : logicalIdx;
}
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
static inline uint32_t randBetween(uint16_t lo, uint16_t hi) { return lo + (uint32_t)random(hi - lo + 1); }
void fadeTrail(uint32_t now) {
  uint32_t dt = now - lastTrailUpdateMs;
  if (!dt) return;
  uint16_t dec = (uint16_t)((255UL * dt) / TRAIL_FADE_MS);
  if (dec) {
    for (uint8_t i = 0; i < GOLD_COUNT; i++) {
      trailLevel[i] = (trailLevel[i] > dec) ? (trailLevel[i] - dec) : 0;
    }
    lastTrailUpdateMs = now;
  }
}
void resetSequence(uint32_t now) {
  mode = ACCEL_PULSE;
  pulseStep = 0;
  pulseStartMs = now;
  runIndex = 1;
  for (uint8_t i = 0; i < GOLD_COUNT; i++) trailLevel[i] = 0;
}

// ================= AUDIO (BUSY on D2) with guards =================
const uint8_t DF_RX = 10;   // Nano RX  <- DF TX
const uint8_t DF_TX = 11;   // Nano TX  -> DF RX (use ~1k in series)
const uint8_t BUSY_PIN = 2; // DFPlayer BUSY (LOW=playing on most modules)
const bool INVERT_BUSY = false; // set true if BUSY logic is inverted

SoftwareSerial dfSerial(DF_RX, DF_TX);
DFRobotDFPlayerMini df;

const uint8_t FOLDER_NUM   = 1;   // "01"
const uint8_t FIRST_TRACK  = 1;   // 001.xxx
const uint8_t LAST_TRACK   = 2;   // set to highest file number you have
const uint8_t START_VOLUME = 25;  // 0..30

uint8_t currentTrack = FIRST_TRACK;
bool    dfReady = false;

// BUSY edge/command guards
bool     busyPrev = true;          // HIGH = idle (with INPUT_PULLUP)
uint32_t busyChangeAt = 0;
const uint16_t BUSY_DEBOUNCE_MS = 80;

uint32_t lastPlayCmdMs = 0;
uint32_t trackStartMs  = 0;
const uint16_t REPLAY_GUARD_MS = 1000;
const uint16_t FINISH_VALID_MS = 1500;

inline bool rawBusy() { return digitalRead(BUSY_PIN); }
inline bool isBusyIdleRaw(bool raw) { bool lvl = raw ^ INVERT_BUSY; return (lvl == HIGH); }
inline bool isPlayingRaw(bool raw) { return !isBusyIdleRaw(raw); }

void playCurrentGuarded() {
  uint32_t now = millis();
  if (now - lastPlayCmdMs < REPLAY_GUARD_MS) return; // prevent rapid restarts
  df.playFolder(FOLDER_NUM, currentTrack);
  lastPlayCmdMs = now;
  trackStartMs  = now;
}
void nextTrackLooping() {
  currentTrack = (currentTrack >= LAST_TRACK) ? FIRST_TRACK : (currentTrack + 1);
  playCurrentGuarded();
}
bool initDF() {
  dfSerial.begin(9600);
  delay(1000);                      // give module time to boot
  if (!df.begin(dfSerial)) return false;
  df.setTimeOut(1000);
  df.outputDevice(DFPLAYER_DEVICE_SD);
  df.volume(START_VOLUME);
  df.EQ(DFPLAYER_EQ_NORMAL);
  delay(200);
  currentTrack = FIRST_TRACK;
  playCurrentGuarded();
  return true;
}

// ================= SETUP =================
void setup() {
  MCUSR = 0;        // clear reset flags
  wdt_disable();    // make sure WDT is off during init

  // ... your existing setup ...

  lastRebootMs = millis();
  strip.begin();
  strip.show();
  randomSeed(analogRead(A0));

  // 2s Zones Test to confirm mapping: gold(0..9), blue(10..14), white(15..16)
  strip.clear();
  for (uint8_t i = 0; i < GOLD_COUNT; i++) strip.setPixelColor(PIX(i), strip.Color(60, 40, 0));
  for (uint8_t k = 0; k < BLUE_COUNT; k++) strip.setPixelColor(PIX(GOLD_COUNT+k), strip.Color(0, 0, 50));
  for (uint8_t l = 0; l < LIGHTNING_COUNT; l++) strip.setPixelColor(PIX(GOLD_COUNT+BLUE_COUNT+l), strip.Color(60, 60, 60));
  strip.show();
  delay(2000);
  strip.clear();
  strip.show();

  uint32_t now = millis();
  resetSequence(now);
  lastTrailUpdateMs = now;

  for (uint8_t i = 0; i < BLUE_COUNT; i++) {
    blue[i].phase = (i / 5.0f);
    blue[i].blinkActive = false;
    blue[i].blinkEndAt = 0;
    blue[i].nextBlinkAt = now + randBetween(BLINK_GAP_MIN_MS, BLINK_GAP_MAX_MS);
  }

  for (uint8_t i = 0; i < LIGHTNING_COUNT; i++) {
    lightning[i].inBurst     = false;
    lightning[i].flashesLeft = 0;
    lightning[i].nextEventAt = now + randBetween(L_BURST_GAP_MIN, L_BURST_GAP_MAX);
    lightning[i].flashEndAt  = 0;
    lightning[i].level       = 0;
  }

  pinMode(BUSY_PIN, INPUT_PULLUP);
  busyPrev = rawBusy();
  dfReady  = initDF();
}

// ================= LOOP =================
void loop() {
  if (millis() - lastRebootMs >= REBOOT_INTERVAL_MS) {
    rebootNow();  // triggers a clean restart
  }
  uint32_t now = millis();

  // ---- AUDIO (BUSY with guards + watchdog) ----
  if (!dfReady) {
    static uint32_t lastTry = 0;
    if (now - lastTry > 2000) { lastTry = now; dfReady = initDF(); }
  } else {
    bool rb = rawBusy();
    if (rb != busyPrev && (now - busyChangeAt > BUSY_DEBOUNCE_MS)) {
      busyChangeAt = now;
      bool wasIdle = isBusyIdleRaw(busyPrev), nowIdle = isBusyIdleRaw(rb);
      bool wasPlay = !wasIdle,           nowPlay = !nowIdle;

      if (wasIdle && nowPlay) {
        trackStartMs = now; // track really started
      }
      if (wasPlay && nowIdle) {
        if (now - trackStartMs >= FINISH_VALID_MS) nextTrackLooping(); // true finish
      }
      busyPrev = rb;
    }

    // Idle watchdog: if idle for > 3s, re-play current track
    static uint32_t lastWatch = 0;
    if (isBusyIdleRaw(rb)) {
      if (now - lastWatch > 3000) { playCurrentGuarded(); lastWatch = now; }
    } else {
      lastWatch = now;
    }
  }

  // ---- GOLD ZONE (logical 0..9) — ALWAYS RUNNING ----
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
    float wave = 0.5f - 0.5f * cosf(2.0f * PI * t); // 0..1..0
    brightIndex = 0;
    brightLevel = PULSE_MIN_BRIGHT + (uint8_t)((PULSE_MAX_BRIGHT - PULSE_MIN_BRIGHT) * wave);

  } else { // RUN_DOWN
    brightIndex = runIndex;
    brightLevel = PULSE_MAX_BRIGHT;
    trailLevel[brightIndex] = 255;
    if (now >= nextRunStep) {
      nextRunStep += RUN_STEP_MS;
      if (++runIndex >= GOLD_COUNT) {
        resetSequence(now); // immediately restart
      }
    }
  }

  for (uint8_t i = 0; i < GOLD_COUNT; i++) {
    uint8_t level = BG_BRIGHTNESS;
    if (trailLevel[i] > level) level = trailLevel[i];
    if (i == brightIndex && brightLevel > level) level = brightLevel;
    strip.setPixelColor(PIX(i), scaledColor(GOLD_R, GOLD_G, GOLD_B, level));
  }

  // ---- BLUE ZONE (logical 10..14) — ALWAYS RUNNING ----
  for (uint8_t k = 0; k < BLUE_COUNT; k++) {
    uint8_t idx = GOLD_COUNT + k; // 10..14 logical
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
    strip.setPixelColor(PIX(idx), scaledColor(BLUE_R, BLUE_G, BLUE_B, level));
  }

  // ---- LIGHTNING ZONE (logical 15..16) — ALWAYS ON ----
  for (uint8_t li = 0; li < LIGHTNING_COUNT; li++) {
    uint8_t idx = GOLD_COUNT + BLUE_COUNT + li; // 15, 16 logical
    LightningState &S = lightning[li];

    if (!S.inBurst) {
      if (now >= S.nextEventAt) {
        S.inBurst     = true;
        S.flashesLeft = (uint8_t)randBetween(L_FLASHES_MIN, L_FLASHES_MAX);
        S.nextEventAt = now; // start immediately
      }
    }

    if (S.inBurst) {
      if (now >= S.nextEventAt && S.flashesLeft > 0) {
        // start a flash
        S.level      = (uint8_t)randBetween(L_MIN_LEVEL, L_MAX_LEVEL);
        S.flashEndAt = now + randBetween(L_FLASH_MIN_MS, L_FLASH_MAX_MS);
        S.nextEventAt = S.flashEndAt + randBetween(L_IFLASH_GAP_MIN, L_IFLASH_GAP_MAX);
        S.flashesLeft--;
      }
      if (S.flashesLeft == 0 && now >= S.nextEventAt) {
        // end of burst -> schedule next burst
        S.inBurst     = false;
        S.level       = 0;
        S.nextEventAt = now + randBetween(L_BURST_GAP_MIN, L_BURST_GAP_MAX);
      }
    }

    // render lightning: bright white during flash with a tiny random jitter
    uint8_t out = 0;
    if (S.inBurst && now < S.flashEndAt) {
      int16_t jitter = (int16_t)randBetween(0, 24); // flicker
      out = (S.level > jitter) ? (S.level - jitter) : 0;
    }
    strip.setPixelColor(PIX(idx), scaledColor(255, 255, 255, out)); // white lightning
  }

  strip.show();
  delay(1);
}
