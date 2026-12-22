\
/*
  SIMON with NeoPixels + toneAC + Arcade Buttons
  Board: Arduino Uno/Nano (ATmega328P)
  LEDs:  First 4 NeoPixels used as R,G,B,Y
  Sound: toneAC on pins 9 and 10
  New features:
    - Adjustable BRIGHTNESS (cycle via quick double-tap of START)
    - Difficulty modes EASY/NORMAL/HARD (cycle via long-hold START)
*/

#include <Adafruit_NeoPixel.h>
#include <toneAC.h>

// ------------------ Pins ------------------
#define PIN_PIXELS     6
#define NUM_PIXELS     4          // we use pixels 0..3

// Button pins (wired to GND; use INPUT_PULLUP)
#define BTN_RED        2
#define BTN_GRN        3
#define BTN_BLU        4
#define BTN_YEL        5
#define BTN_START      7          // START/RESET

// ------------------ Game limits ------------------
#define MAX_SEQUENCE      100
#define IDLE_TIMEOUT_MS   60000UL  // 1 min to enter attract mode

// Debounce
#define DEBOUNCE_MS       20

// toneAC volumes 0..10
#define VOL 8

// ------------------ Difficulty profiles ------------------
enum Diff { EASY=0, NORMAL=1, HARD=2 };
struct DiffProfile {
  uint16_t stepHoldBase;
  uint16_t stepHoldMin;
  uint8_t  stepHoldDecay;
  uint16_t inputTimeout;
};

DiffProfile DIFFS[3] = {
  /*EASY  */ { 650, 260, 12, 8000 },
  /*NORMAL*/ { 600, 200, 18, 6000 },
  /*HARD  */ { 520, 180, 28, 4500 }
};
Diff curDiff = NORMAL;

// ------------------ Brightness ------------------
uint8_t BRIGHT_LEVELS[4] = { 40, 100, 180, 255 };
uint8_t brightIdx = 2; // default ~180

// ------------------ Colors ------------------
Adafruit_NeoPixel strip(NUM_PIXELS, PIN_PIXELS, NEO_GRB + NEO_KHZ800);

#define COFF    strip.Color(  0,   0,   0)
#define CWHITE  strip.Color(200, 200, 200)
#define CRED    strip.Color(0,   255,   0)
#define CGRN    strip.Color(  255, 0,   0)
#define CBLU    strip.Color(  0,   0, 255)
#define CYEL    strip.Color(255, 180,   0)

// Frequencies per pad (Hz)
const uint16_t padTone[4] = { 392, 494, 262, 330 }; // G4, B4, C4, E4

// Pixel colors by pad index 0..3 (R,G,B,Y)
uint32_t padColor[4];

// Sequence storage
uint8_t sequence[MAX_SEQUENCE];
uint8_t levelLen = 1;

// Bookkeeping
unsigned long lastActionMs = 0;

// Debounce helper
struct Debounce {
  uint8_t pin;
  bool    stable;
  bool    lastRead;
  unsigned long tLast;
};

Debounce dbRed   = { BTN_RED,  HIGH, HIGH, 0 };
Debounce dbGrn   = { BTN_GRN,  HIGH, HIGH, 0 };
Debounce dbBlu   = { BTN_BLU,  HIGH, HIGH, 0 };
Debounce dbYel   = { BTN_YEL,  HIGH, HIGH, 0 };
Debounce dbStart = { BTN_START, HIGH, HIGH, 0 };

Debounce* pads[4] = { &dbRed, &dbGrn, &dbBlu, &dbYel };

// ------------------ Utility ------------------
void setAll(uint32_t c) {
  for (uint16_t i = 0; i < NUM_PIXELS; i++) strip.setPixelColor(i, c);
  strip.show();
}

void blinkAll(uint32_t c, uint8_t times, uint16_t onMs, uint16_t offMs) {
  for (uint8_t i = 0; i < times; i++) {
    setAll(c);
    delay(onMs);
    setAll(COFF);
    delay(offMs);
  }
}

void playTone(uint16_t f, uint16_t lenMs) {
  toneAC(f, VOL, lenMs, true);
}

void silence() { toneAC(); }

void lightPad(uint8_t idx, uint16_t holdMs) {
  strip.setPixelColor(idx, padColor[idx]);
  strip.show();
  playTone(padTone[idx], holdMs);
  delay(holdMs);
  strip.setPixelColor(idx, COFF);
  strip.show();
  delay(160); // gap
}

void lightPadWhile(uint8_t idx) {
  strip.setPixelColor(idx, padColor[idx]);
  strip.show();
  playTone(padTone[idx], 0); // continuous
}

void successJingle() {
  const uint16_t notes[] = { 262, 330, 392, 523 };
  for (uint8_t i = 0; i < 4; i++) {
    playTone(notes[i], 140);
    setAll(CWHITE);
    delay(80);
    setAll(COFF);
    delay(60);
  }
}

void startJingle() {
  const uint16_t notes[] = { 262, 330, 392 };
  for (uint8_t i = 0; i < 3; i++) { playTone(notes[i], 120); delay(130); }
}

void failJingle() {
  for (int f = 500; f >= 160; f -= 10) { playTone(f, 10); delay(6); }
  silence();
}

void attractTick() {
  static uint8_t p = 0;
  setAll(COFF);
  strip.setPixelColor(p, CWHITE);
  strip.show();
  p = (p + 1) % NUM_PIXELS;
  playTone(120, 8);
  delay(90);
}

bool debounceUpdate(Debounce &db) {
  bool raw = digitalRead(db.pin);
  if (raw != db.lastRead) {
    db.lastRead = raw;
    db.tLast = millis();
  } else if ((millis() - db.tLast) >= DEBOUNCE_MS && raw != db.stable) {
    db.stable = raw;
    return true;
  }
  return false;
}

int8_t anyPadPressed() {
  for (uint8_t i = 0; i < 4; i++) {
    debounceUpdate(*pads[i]);
    if (pads[i]->stable == LOW) return i; // active LOW
  }
  return -1;
}

bool startPressed() { debounceUpdate(dbStart); return (dbStart.stable == LOW); }

void waitForAllReleased() {
  bool allHigh = false;
  while (!allHigh) {
    allHigh = true;
    for (uint8_t i = 0; i < 4; i++) {
      debounceUpdate(*pads[i]);
      if (pads[i]->stable == LOW) allHigh = false;
    }
    debounceUpdate(dbStart);
  }
}

// ------------------ Difficulty & brightness helpers ------------------
uint16_t levelHoldMs(uint8_t levelLen) {
  DiffProfile &d = DIFFS[curDiff];
  long ms = (long)d.stepHoldBase - (long)(levelLen - 1) * d.stepHoldDecay;
  if (ms < d.stepHoldMin) ms = d.stepHoldMin;
  return (uint16_t)ms;
}

void applyBrightness() {
  strip.setBrightness(BRIGHT_LEVELS[brightIdx]);
  strip.show();
}

void showDiffIndicator() {
  // Blink 1/2/3 times in green to show EASY/NORMAL/HARD
  uint8_t times = (uint8_t)curDiff + 1;
  for (uint8_t i=0;i<times;i++){
    setAll(CGRN);
    playTone(500 + i*120, 120);
    delay(130);
    setAll(COFF);
    delay(120);
  }
}

void showBrightnessIndicator() {
  // Flash white proportional to brightness step
  uint8_t times = brightIdx + 1;
  for (uint8_t i=0;i<times;i++){
    setAll(CWHITE);
    playTone(700, 80);
    delay(90);
    setAll(COFF);
    delay(100);
  }
}

// ------------------ Gameplay ------------------
void playBackSequence(uint8_t upto) {
  uint16_t hold = levelHoldMs(upto);
  delay(250);
  for (uint8_t i = 0; i < upto; i++) lightPad(sequence[i], hold);
}

bool getPlayerTurn(uint8_t upto) {
  DiffProfile &d = DIFFS[curDiff];
  for (uint8_t i = 0; i < upto; i++) {
    unsigned long waitStart = millis();
    int8_t pad = -1;
    // Wait for a pad press or timeout
    while (true) {
      pad = anyPadPressed();
      if (pad >= 0) break;
      if (millis() - waitStart > d.inputTimeout) return false; // timeout = fail
    }
    // Light & tone while held
    lightPadWhile(pad);
    if (pad != sequence[i]) {
      delay(200);
      silence();
      strip.setPixelColor(pad, COFF);
      strip.show();
      return false;
    }
    while (anyPadPressed() >= 0) { /* keep tone while held */ }
    silence();
    strip.setPixelColor(pad, COFF);
    strip.show();
    delay(80);
  }
  return true;
}

void newSequence() {
  for (uint8_t i = 0; i < MAX_SEQUENCE; i++) sequence[i] = random(0, 4);
  levelLen = 1;
}

// ------------------ Start button gestures ------------------
// Quick double-tap START => cycle brightness
// Long-hold START (>=1200ms) => cycle difficulty
bool detectStartDoubleTap() {
  // Wait for release of first tap
  unsigned long firstDown = millis();
  while (startPressed()) { if (millis() - firstDown > 500) return false; }
  // Wait brief window for second press
  unsigned long window = millis();
  while (millis() - window < 500) {
    if (startPressed()) {
      while (startPressed()) { /* wait release */ }
      return true;
    }
  }
  return false;
}

bool detectStartLongHold() {
  unsigned long t0 = millis();
  while (startPressed()) {
    if (millis() - t0 >= 1200) {
      while (startPressed()) { /* keep holding then release */ }
      return true;
    }
  }
  return false;
}

// ------------------ Setup/Loop ------------------
void setup() {
  pinMode(BTN_RED,   INPUT_PULLUP);
  pinMode(BTN_GRN,   INPUT_PULLUP);
  pinMode(BTN_BLU,   INPUT_PULLUP);
  pinMode(BTN_YEL,   INPUT_PULLUP);
  pinMode(BTN_START, INPUT_PULLUP);

  strip.begin();
  strip.setBrightness(BRIGHT_LEVELS[brightIdx]);
  strip.show();

  // Assign pad colors
  padColor[0] = CRED;
  padColor[1] = CGRN;
  padColor[3] = CBLU;
  padColor[2] = CYEL;

  randomSeed(analogRead(A0) ^ micros());

  startJingle();
  blinkAll(CWHITE, 2, 120, 120);

  newSequence();
  lastActionMs = millis();
}

void loop() {
  // Idle attract mode
  if (millis() - lastActionMs > IDLE_TIMEOUT_MS) {
    attractTick();
    if (anyPadPressed() >= 0 || startPressed()) {
      setAll(COFF);
      while (anyPadPressed() >= 0 || startPressed()) { /* wait release */ }
      startJingle();
      lastActionMs = millis();
    }
    return;
  }

  // START button gestures for settings
  if (startPressed()) {
    // Check for double-tap first (brightness)
    if (detectStartDoubleTap()) {
      brightIdx = (brightIdx + 1) % 4;
      applyBrightness();
      showBrightnessIndicator();
      lastActionMs = millis();
      // small guard
      delay(200);
      return;
    }
    // Else maybe it's a long-hold (difficulty)
    if (detectStartLongHold()) {
      curDiff = (Diff)((curDiff + 1) % 3);
      showDiffIndicator();
      lastActionMs = millis();
      delay(200);
      return;
    }
    // Simple single-tap START => reset/new game
    while (startPressed()) { /* wait release */ }
    blinkAll(CWHITE, 2, 120, 120);
    startJingle();
    newSequence();
    lastActionMs = millis();
    return;
  }

  // Show the sequence for this level
  playBackSequence(levelLen);

  // Player input
  bool ok = getPlayerTurn(levelLen);
  lastActionMs = millis();

  if (!ok) {
    failJingle();
    for (uint8_t i = 0; i < 3; i++) { setAll(CRED); delay(120); setAll(COFF); delay(120); }
    newSequence();
    delay(400);
    return;
  }

  successJingle();
  setAll(COFF);
  for (uint8_t i = 0; i < 2; i++) { setAll(CWHITE); delay(70); setAll(COFF); delay(70); }

  if (levelLen < MAX_SEQUENCE) levelLen++;

  // Optional win condition at length 21
  if (levelLen == 21) {
    for (uint8_t i = 0; i < 6; i++) {
      setAll((i % 2) ? CWHITE : CYEL);
      playTone(523 + i * 50, 120);
      delay(130);
    }
    setAll(COFF);
    newSequence();
    delay(500);
  }
}
