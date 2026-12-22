\
/*
  Space Invaders LED Demo (5x10 NeoPixel) with Arcade-Inspired Sounds
  - Invaders (green) on rows 0..2 sweep left<->right and PAUSE on edge bounce (no off-screen)
  - Gun (white) on row 4 auto-pans; missile flash (red) on row 3 only
  - Gun can be hit randomly when aligned with invaders (3 lives)
  - Win: all invaders destroyed (board flashes white)
  - Lose: 3 gun hits (board flashes green)
  - Sounds: invader "march" (4-step bass), shot, crunchy hit, start/win/lose cues
*/

#include <Adafruit_NeoPixel.h>

/*** === CONFIG === ***/
#define LED_PIN       6        // NeoPixel data pin
#define ROWS          5
#define COLS          10
#define NUM_PIXELS    (ROWS * COLS)
#define BRIGHTNESS    80
#define SERPENTINE    1        // 1 = zig-zag rows, 0 = straight rows

// Colors (R,G,B)
#define COLOR_BG      0, 0, 0          // off
#define COLOR_INV     255, 0, 0        // invaders: green
#define COLOR_GUN     255, 255, 255    // gun: white
#define COLOR_MISSILE 0, 255, 0        // missile + ship hit flash: red

// Timing (favor the gun)
const uint16_t stepDelayMs   = 120;     // main tick
const uint8_t  fireEveryN    = 3;       // fire more often
const uint8_t  gunSpeedN     = 1;       // gun step cadence
const uint8_t  invSpeedN     = 4;       // invader step cadence

// Enemy-hit randomness (rarer enemy hits)
const uint8_t  enemyCheckEveryN = 6;    // check less often
const uint8_t  enemyHitChance   = 6;    // 1-in-6 chance when aligned

// Flash animations
const uint8_t  gunHitFlashFrames   = 4;   // red frames on gun hit
const uint8_t  shipHitFlashFrames  = 4;   // red frames at ship cell before removal
const uint8_t  endFlashCycles      = 6;   // number of on/off flashes for win/lose
const uint16_t endFlashDelayMs     = 140; // timing for win/lose flashing

Adafruit_NeoPixel strip(NUM_PIXELS, LED_PIN, NEO_GRB + NEO_KHZ800);

/*** === GAME STATE === ***/
// Invaders in rows 0..2
bool    inv[3][COLS];            // alive cells
uint8_t expTimer[3][COLS];       // explosion (hit) flash timers at fixed cells

// Invader sweep
int8_t   invDir = +1;
uint8_t  invStepCounter = 0;

// Gun (row 4)
uint8_t gunCol = 0;
int8_t  gunDir = +1;
uint8_t gunStepCounter = 0;
uint8_t gunLives = 3;

// Missile demo (row 3, same column as gun)
bool     showMissile = false;
uint8_t  fireCounter = 0;

// Enemy hit checks
uint8_t enemyCheckCounter = 0;

// Animation state
enum GameState { PLAYING, WIN_FLASH, LOSE_FLASH } state = PLAYING;
uint8_t       gunHitFlashCount = 0;   // per-hit short flash
uint8_t       endFlashCount = 0;      // win/lose flash cycles
bool          endFlashOn = false;     // toggler for end sequence
unsigned long lastEndFlashMs = 0;

/*** === SOUND ENGINE: Space-Invaders-inspired === ***/
struct Note { uint16_t freq; uint16_t dur; }; // ms

#define BUZZER_PIN 9

// March (4 steps), bass-like on a piezo
const uint16_t INV_STEP_FREQS[4] = { 110, 98, 87, 82 }; // Hz

// Gun shot: fast chirp up->down
const Note SFX_FIRE_SEQ[] = { {2200, 30}, {1400, 40} };

// Start / Win / Loss cues
const Note SFX_START_SEQ[] = { {440, 80}, {523, 80} };             // A4 C5
const Note SFX_WIN_SEQ[]   = { {494, 90}, {659, 110}, {988,120} }; // B4 E5 B5
const Note SFX_LOSE_SEQ[]  = { {349, 120}, {294, 120}, {233,160} };// F4 D4 A#3

struct PlayState {
  const Note* seq = nullptr;
  uint8_t len = 0;
  uint8_t idx = 0;
  unsigned long endMs = 0;
  bool active = false;
  bool noiseMode = false;       // crunchy explosion via random slices
  unsigned long noiseSliceEnd = 0;
  unsigned long noiseUntil = 0;
} sfx;

void startSeq(const Note* seq, uint8_t len) {
  sfx.seq = seq; sfx.len = len; sfx.idx = 0; sfx.active = (len > 0);
  sfx.noiseMode = false;
  if (!sfx.active) { noTone(BUZZER_PIN); return; }
  tone(BUZZER_PIN, sfx.seq[0].freq, sfx.seq[0].dur);
  sfx.endMs = millis() + sfx.seq[0].dur;
}

void startNoise(uint16_t durationMs) {
  sfx.active = true;
  sfx.noiseMode = true;
  sfx.noiseUntil = millis() + durationMs;
  uint16_t f = random(120, 800);
  uint16_t d = random(12, 26);
  tone(BUZZER_PIN, f, d);
  sfx.noiseSliceEnd = millis() + d;
}

void updateSfx() {
  if (!sfx.active) return;
  unsigned long now = millis();

  if (sfx.noiseMode) {
    if (now >= sfx.noiseUntil) {
      sfx.active = false; noTone(BUZZER_PIN); return;
    }
    if (now >= sfx.noiseSliceEnd) {
      uint16_t f = random(100, 900);
      uint16_t d = random(10, 24);
      tone(BUZZER_PIN, f, d);
      sfx.noiseSliceEnd = now + d;
    }
    return;
  }

  if (now >= sfx.endMs) {
    sfx.idx++;
    if (sfx.idx >= sfx.len) { sfx.active = false; noTone(BUZZER_PIN); return; }
    tone(BUZZER_PIN, sfx.seq[sfx.idx].freq, sfx.seq[sfx.idx].dur);
    sfx.endMs = now + sfx.seq[sfx.idx].dur;
  }
}

// Convenience triggers
void triggerFire()   { startSeq(SFX_FIRE_SEQ,  sizeof(SFX_FIRE_SEQ)/sizeof(Note)); }
void triggerStart()  { startSeq(SFX_START_SEQ, sizeof(SFX_START_SEQ)/sizeof(Note)); }
void triggerWin()    { startSeq(SFX_WIN_SEQ,   sizeof(SFX_WIN_SEQ)/sizeof(Note)); }
void triggerLose()   { startSeq(SFX_LOSE_SEQ,  sizeof(SFX_LOSE_SEQ)/sizeof(Note)); }
void triggerHit()    { startNoise(180); } // crunchy “explosion” ~180ms

// Invader “march” (4-step) that speeds up as invaders dwindle
uint8_t marchStep = 0;

uint16_t countInvaders() {
  uint16_t n = 0;
  for (uint8_t r = 0; r < 3; r++)
    for (uint8_t c = 0; c < COLS; c++)
      if (inv[r][c]) n++;
  return n;
}

uint16_t marchStepDuration(uint16_t invCount) {
  // (50 invaders) ≈ 140 ms … (1 invader) ≈ 45 ms
  uint16_t maxMs = 140, minMs = 45;
  if (invCount < 1) invCount = 1;
  if (invCount > 50) invCount = 50;
  uint16_t span = maxMs - minMs;
  uint16_t pos  = (invCount - 1) * span / 49;
  return minMs + pos;
}

void triggerInvaderMarch(uint16_t invCount) {
  uint16_t dur = marchStepDuration(invCount);
  uint16_t f   = INV_STEP_FREQS[marchStep & 0x03];
  marchStep = (marchStep + 1) & 0x03;
  uint16_t toneDur = (dur > 10) ? (dur - 10) : dur;
  tone(BUZZER_PIN, f, toneDur);
}

/*** === UTILS === ***/
uint16_t idx(uint8_t r, uint8_t c) {
  if (r >= ROWS) r = ROWS - 1;
  if (c >= COLS) c = COLS - 1;
  if (SERPENTINE) {
    if (r % 2 == 0) return r * COLS + c;               // even row L->R
    else             return r * COLS + (COLS - 1 - c); // odd row  R->L
  } else {
    return r * COLS + c;
  }
}

void setPixel(uint8_t r, uint8_t c, uint8_t R, uint8_t G, uint8_t B) {
  strip.setPixelColor(idx(r, c), strip.Color(R, G, B));
}

void clearStrip() {
  for (uint16_t i = 0; i < NUM_PIXELS; i++) strip.setPixelColor(i, 0);
}

/*** === INIT === ***/
void seedRandom() {
  randomSeed(analogRead(A0) ^ micros());
}

void initInvaders() {
  for (uint8_t r = 0; r < 3; r++) {
    for (uint8_t c = 0; c < COLS; c++) {
      inv[r][c] = (c < 5);    // left-most 5 columns alive to start
      expTimer[r][c] = 0;     // clear explosion timers
    }
  }
  invDir = +1;
}

void resetGame(bool playStartSfx = true) {
  initInvaders();
  gunCol = 0;
  gunDir = +1;
  gunLives = 3;
  showMissile = false;
  fireCounter = 0;
  enemyCheckCounter = 0;
  invStepCounter = 0;
  gunStepCounter = 0;
  gunHitFlashCount = 0;
  endFlashCount = 0;
  endFlashOn = false;
  state = PLAYING;
  if (playStartSfx) triggerStart();
}

/*** === RENDER === ***/
void drawPlaying() {
  clearStrip();

  // Invaders (green) + explosions (red flash stays put)
  for (uint8_t r = 0; r < 3; r++) {
    for (uint8_t c = 0; c < COLS; c++) {
      if (expTimer[r][c] > 0) {
        setPixel(r, c, COLOR_MISSILE); // red explosion flash
      } else if (inv[r][c]) {
        setPixel(r, c, COLOR_INV);     // alive invader (green)
      }
    }
  }

  // Missile flash (row 3 only)
  if (showMissile) setPixel(3, gunCol, COLOR_MISSILE);

  // Gun (row 4), flash red briefly when hit
  if (gunHitFlashCount > 0) setPixel(4, gunCol, COLOR_MISSILE);
  else                      setPixel(4, gunCol, COLOR_GUN);

  strip.show();
}

void drawEndFlash(uint8_t R, uint8_t G, uint8_t B) {
  clearStrip();
  if (endFlashOn) {
    for (uint8_t r = 0; r < ROWS; r++)
      for (uint8_t c = 0; c < COLS; c++)
        setPixel(r, c, R, G, B);
  }
  strip.show();
}

/*** === LOGIC === ***/
bool anyInvaderInCol(uint8_t col) {
  for (uint8_t r = 0; r < 3; r++) if (inv[r][col]) return true;
  return false;
}

bool allInvadersGone() {
  for (uint8_t r = 0; r < 3; r++)
    for (uint8_t c = 0; c < COLS; c++)
      if (inv[r][c]) return false;
  return true;
}

void moveGun() {
  gunStepCounter++;
  if (gunStepCounter < gunSpeedN) return;
  gunStepCounter = 0;

  if ((gunDir > 0 && gunCol == COLS - 1) || (gunDir < 0 && gunCol == 0)) gunDir = -gunDir;
  gunCol += gunDir;
}

// --- UPDATED: strict in-bounds sweep with PAUSE-ON-BOUNCE ---
void moveInvaders() {
  invStepCounter++;
  if (invStepCounter < invSpeedN) return;
  invStepCounter = 0;

  // Find current min/max occupied columns among invaders
  int8_t minC = COLS, maxC = -1;
  for (uint8_t r = 0; r < 3; r++) {
    for (uint8_t c = 0; c < COLS; c++) {
      if (inv[r][c]) { if (c < minC) minC = c; if (c > maxC) maxC = c; }
    }
  }
  if (maxC < 0) return; // no invaders

  // Bounce check first; pause on the bounce tick
  if ((invDir > 0 && maxC == COLS - 1) || (invDir < 0 && minC == 0)) {
    invDir = -invDir;
    return; // PAUSE on bounce, do not shift this tick
  }

  // Safe to shift by one
  if (invDir > 0) {
    for (uint8_t r = 0; r < 3; r++) {
      for (int c = COLS - 1; c >= 0; c--) {
        inv[r][c] = (c > 0) ? inv[r][c - 1] : false;
      }
    }
  } else {
    for (uint8_t r = 0; r < 3; r++) {
      for (uint8_t c = 0; c < COLS; c++) {
        inv[r][c] = (c < COLS - 1) ? inv[r][c + 1] : false;
      }
    }
  }
}

void decrementExplosions() {
  for (uint8_t r = 0; r < 3; r++)
    for (uint8_t c = 0; c < COLS; c++)
      if (expTimer[r][c] > 0) expTimer[r][c]--;
}

void fireMissileAndResolve() {
  // Show missile this frame (ROW 3 ONLY)
  showMissile = true;

  // Start SFX
  triggerFire();

  // Pick a random invader in this column, if any (topmost first)
  uint8_t candidates[3]; uint8_t n = 0;
  for (uint8_t r = 0; r < 3; r++) if (inv[r][gunCol]) candidates[n++] = r;

  if (n > 0) {
    uint8_t rPick = candidates[random(0, n)];
    // explosion flash at fixed cell and remove the invader immediately
    inv[rPick][gunCol] = false;
    expTimer[rPick][gunCol] = shipHitFlashFrames;
  }
}

void maybeEnemyHitGun() {
  enemyCheckCounter++;
  if (enemyCheckCounter < enemyCheckEveryN) return;
  enemyCheckCounter = 0;

  if (!anyInvaderInCol(gunCol)) return;

  // Random chance (1/enemyHitChance)
  if (random(enemyHitChance) == 0) {
    gunLives = (gunLives > 0) ? gunLives - 1 : 0;
    gunHitFlashCount = gunHitFlashFrames;
    gunCol = 0;   // respawn at column 0
    gunDir = +1;  // head right again
    triggerHit();
  }
}

/*** === ARDUINO === ***/
void setup() {
  strip.begin();
  strip.setBrightness(BRIGHTNESS);
  strip.show();
  pinMode(BUZZER_PIN, OUTPUT);
  seedRandom();
  resetGame(true); // also plays start sound
}

void loop() {
  // Update sound engine frequently (non-blocking)
  updateSfx();

  switch (state) {
    case PLAYING: {
      moveInvaders();
      moveGun();

      fireCounter++;
      if (fireCounter >= fireEveryN) {
        fireCounter = 0;
        fireMissileAndResolve();
      } else {
        showMissile = false; // missile only appears on row 3 briefly
      }

      maybeEnemyHitGun();

      if (gunHitFlashCount > 0) gunHitFlashCount--;
      decrementExplosions();

      if (allInvadersGone()) {
        state = WIN_FLASH; endFlashCount = 0; endFlashOn = false; lastEndFlashMs = 0;
        triggerWin();
      } else if (gunLives == 0) {
        state = LOSE_FLASH; endFlashCount = 0; endFlashOn = false; lastEndFlashMs = 0;
        triggerLose();
      }

      drawPlaying();
      delay(stepDelayMs);
    } break;

    case WIN_FLASH: {
      unsigned long now = millis();
      if (now - lastEndFlashMs >= endFlashDelayMs) {
        lastEndFlashMs = now;
        endFlashOn = !endFlashOn;
        if (endFlashOn) endFlashCount++;
      }
      drawEndFlash(255, 255, 255); // white
      if (endFlashCount >= endFlashCycles) resetGame(true); // also plays start sound
    } break;

    case LOSE_FLASH: {
      unsigned long now = millis();
      if (now - lastEndFlashMs >= endFlashDelayMs) {
        lastEndFlashMs = now;
        endFlashOn = !endFlashOn;
        if (endFlashOn) endFlashCount++;
      }
      drawEndFlash(COLOR_INV); // green
      if (endFlashCount >= endFlashCycles) resetGame(true); // also plays start sound
    } break;
  }
}
