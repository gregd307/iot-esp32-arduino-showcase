\
/*
  Space Invaders LED Demo (5x10 NeoPixel) v5
  - toneAC audio with richer melodies (start / win / loss)
  - More elaborate march thuds (slightly varied length/volume)
  - Higher chance for the gun to get hit (demo randomness)
  - Fixed red/green swap by using NEO_RGB pixel order
  - Pause-on-bounce invaders; missile flashes on row 3 only
  - Slower gun (gunSpeedN=3) & slower invaders (stepDelayMs=280)
*/

#include <Adafruit_NeoPixel.h>
#include <toneAC.h>

/*** === CONFIG === ***/
#define LED_PIN       6
#define ROWS          5
#define COLS          10
#define NUM_PIXELS    (ROWS * COLS)
#define BRIGHTNESS    40
#define SERPENTINE    1

// IMPORTANT: If your strip shows red/green swapped, use NEO_RGB:
#define PIXEL_ORDER   NEO_RGB   // (was NEO_GRB); set to match your strip

// Colors (R,G,B)
#define COLOR_BG      0, 0, 0          // off
#define COLOR_INV     0, 255, 0        // invaders: green
#define COLOR_GUN     255, 255, 255    // gun: white
#define COLOR_MISSILE 255, 0, 0        // missile + ship hit flash: red

// Timings
const uint16_t stepDelayMs   = 280;   // slower invader step speed
const uint8_t  fireEveryN    = 3;
const uint8_t  gunSpeedN     = 3;     // slower gun movement
const uint8_t  invSpeedN     = 1;

// Enemy-hit randomness (MORE likely for gun to get hit)
const uint8_t  enemyCheckEveryN = 4;  // check more often
const uint8_t  enemyHitChance   = 3;  // 1-in-3 chance when aligned

// Flash animations
const uint8_t  gunHitFlashFrames   = 4;
const uint8_t  shipHitFlashFrames  = 4;
const uint8_t  endFlashCycles      = 8;   // a bit longer
const uint16_t endFlashDelayMs     = 130; // slightly snappier

Adafruit_NeoPixel strip(NUM_PIXELS, LED_PIN, PIXEL_ORDER + NEO_KHZ800);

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

/*** === SOUND: toneAC & melodies === ***/
struct NoteAC { uint16_t freq; uint8_t vol; uint16_t dur; }; // Hz, 0..10, ms

// Lower, thuddy march (arcade-ish); we’ll vary volume/duration slightly
const uint16_t INV_STEP_FREQS[4] = { 80, 72, 65, 60 };

// Start melody (8 notes)
const NoteAC MELODY_START[] = {
  {392,8,90}, {440,8,90}, {523,8,90}, {659,9,110},
  {784,9,110}, {659,9,110}, {523,8,90}, {440,8,100}
};

// Win melody (longer, bright)
const NoteAC MELODY_WIN[] = {
  {523,8,100},{659,8,110},{784,9,120},{988,9,130},
  {1047,9,130},{1175,10,140},{1319,10,150},{1175,9,130},
  {1047,9,120},{988,9,120},{784,8,110},{659,8,110}
};

// Lose melody (longer, descending/minor)
const NoteAC MELODY_LOSE[] = {
  {440,7,120},{415,7,120},{392,7,120},{370,7,130},
  {349,7,130},{330,7,140},{311,7,150},{294,7,150},
  {277,7,160},{262,7,170},{247,7,180},{233,7,200}
};

void playMelody(const NoteAC* seq, uint8_t len) {
  for (uint8_t i=0;i<len;i++) {
    toneAC(seq[i].freq, seq[i].vol, seq[i].dur);
    delay(seq[i].dur + 10);
  }
}

// A slightly more expressive march “thud” (short + varied volume)
uint8_t marchStep = 0;
void playMarchStep() {
  uint16_t f = INV_STEP_FREQS[marchStep & 0x03];
  uint8_t  v = 5 + (marchStep & 0x01) * 2;      // 5 or 7
  uint16_t d = 90 + (marchStep & 0x02) * 20;    // 90 or 130 ms
  marchStep = (marchStep + 1) & 0x03;
  toneAC(f, v, d);
}

/*** === UTILS === ***/
uint16_t idx(uint8_t r, uint8_t c) {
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

void seedRandom() { randomSeed(analogRead(A0) ^ micros()); }

void initInvaders() {
  for (uint8_t r = 0; r < 3; r++) {
    for (uint8_t c = 0; c < COLS; c++) {
      inv[r][c] = (c < 5);    // left-most 5 columns alive to start
      expTimer[r][c] = 0;
    }
  }
  invDir = +1;
}

void resetGame(bool playStart = true) {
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
  if (playStart) {
    playMelody(MELODY_START, sizeof(MELODY_START)/sizeof(NoteAC));
  }
}

/*** === RENDER === ***/
void drawPlaying() {
  clearStrip();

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

// Strict in-bounds sweep with PAUSE-ON-BOUNCE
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
    playMarchStep(); // thud on bounce as well
    return;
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
  playMarchStep(); // thud on shift
}

void decrementExplosions() {
  for (uint8_t r = 0; r < 3; r++)
    for (uint8_t c = 0; c < COLS; c++)
      if (expTimer[r][c] > 0) expTimer[r][c]--;
}

void fireMissileAndResolve() {
  // Show missile this frame (ROW 3 ONLY)
  showMissile = true;

  // Fire SFX
  toneAC(2200, 10, 35); delay(35);
  toneAC(1400, 10, 45); // slight chirp

  // Pick a random invader in this column, if any (topmost first, random among present)
  uint8_t candidates[3]; uint8_t n = 0;
  for (uint8_t r = 0; r < 3; r++) if (inv[r][gunCol]) candidates[n++] = r;

  if (n > 0) {
    uint8_t rPick = candidates[random(0, n)];
    inv[rPick][gunCol] = false;
    expTimer[rPick][gunCol] = shipHitFlashFrames;

    // Explosion / crunchy burst
    for (uint8_t i=0;i<9;i++) {
      uint16_t f = random(120, 900);
      uint16_t d = random(14, 28);
      toneAC(f, 9, d); delay(d);
    }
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

    // Hit SFX (shorter noisy burst)
    for (uint8_t i=0;i<6;i++) {
      uint16_t f = random(150, 1000);
      uint16_t d = random(12, 24);
      toneAC(f, 9, d); delay(d);
    }
  }
}

/*** === ARDUINO === ***/
void setup() {
  strip.begin();
  strip.setBrightness(BRIGHTNESS);
  strip.show();
  seedRandom();
  resetGame(true); // plays start melody
}

void loop() {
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
        playMelody(MELODY_WIN, sizeof(MELODY_WIN)/sizeof(NoteAC));
      } else if (gunLives == 0) {
        state = LOSE_FLASH; endFlashCount = 0; endFlashOn = false; lastEndFlashMs = 0;
        playMelody(MELODY_LOSE, sizeof(MELODY_LOSE)/sizeof(NoteAC));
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
      if (endFlashCount >= endFlashCycles) resetGame(true);
    } break;

    case LOSE_FLASH: {
      unsigned long now = millis();
      if (now - lastEndFlashMs >= endFlashDelayMs) {
        lastEndFlashMs = now;
        endFlashOn = !endFlashOn;
        if (endFlashOn) endFlashCount++;
      }
      drawEndFlash(COLOR_INV); // green
      if (endFlashCount >= endFlashCycles) resetGame(true);
    } break;
  }
}
