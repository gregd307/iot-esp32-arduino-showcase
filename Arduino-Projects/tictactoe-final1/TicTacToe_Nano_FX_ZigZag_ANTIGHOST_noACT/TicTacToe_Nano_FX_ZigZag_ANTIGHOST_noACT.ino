
#include <Adafruit_NeoPixel.h>

// ===================== CONFIG =====================
#define LED_PIN    6
#define LED_COUNT  9
Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);

// Zig-zag LED index map (zero-based):
// 0 1 2
// 5 4 3
// 6 7 8
const int ledMap[9] = {0, 1, 2, 5, 4, 3, 6, 7, 8};

inline uint32_t C_WHITE() { return strip.Color(255, 255, 255); }
inline uint32_t C_RED()   { return strip.Color(255,  0,  255); }
inline uint32_t C_GREEN() { return strip.Color(  0, 255,   0); }
inline uint32_t C_OFF()   { return strip.Color(  0,   0,   0); }

// Buttons (row-major) + reset
const int buttonPins[9] = {2, 3, 4, 5, 7, 8, 11, 12, A1};
#define RESET_BUTTON A0

// ===================== FX Sound Board (Open-Drain Triggers) =====================
#define FX_T0 9
#define FX_T1 10
#define FX_T2 13
#define FX_T3 A2
#define FX_T4 A3
#define FX_T5 A4
#define FX_T6 A5

const int fxPins[7] = {FX_T0, FX_T1, FX_T2, FX_T3, FX_T4, FX_T5, FX_T6};

// Disable ACT pin support per request
#define FX_ACT_PIN -1

// Pulse timing & enforced gap
const unsigned long FX_PULSE_MS = 220;
const unsigned long FX_GAP_MS   = 350;
unsigned long lastFxAt = 0;

unsigned long soundBusyUntil = 0;
const unsigned long BLOCK_SHORT = 400;
const unsigned long BLOCK_MED   = 1800;
const unsigned long BLOCK_LONG  = 3500;

// ===================== Timing =====================
const unsigned long IDLE_TIMEOUT_MS   = 120000UL;
const unsigned long DEMO_MOVE_MS      = 1600UL;
const unsigned long DEBOUNCE_MS       = 55UL;    // stronger software debounce
const unsigned long RESET_HOLD_MS     = 30UL;
const unsigned long POST_END_PAUSE_MS = 1200UL;

// Anti-ghosting parameters
const unsigned long VALIDATE_MS       = 40UL;    // press must be stable for this window
const unsigned long COOLDOWN_MS       = 120UL;   // refractory period after a valid press

// ===================== State =====================
enum Mode { GAME, DEMO };
Mode mode = GAME;

int  board[9];
int  currentPlayer = 1;
bool gameOver = false;

unsigned long lastActivityMs = 0;
unsigned long lastDemoMoveMs = 0;
unsigned long demoGameOverAt = 0;

unsigned long lastBtnChange[9] = {0};
bool          lastBtnLevel[9]  = {1};
bool          btnLatched[9]    = {0};
unsigned long btnCooldownUntil[9] = {0};

unsigned long lastResetChange = 0;
bool          lastResetLevel  = 1;

bool anyButtonDown(){
  for(int i=0;i<9;i++) if(digitalRead(buttonPins[i])==LOW) return true;
  return false;
}

// ===================== FX Helpers =====================
void fxSetup() {
  for (int i=0;i<7;i++) pinMode(fxPins[i], INPUT);
}

bool fxIsBusy() { return millis() < soundBusyUntil; }

void fxWaitReady() {
  unsigned long start = millis();
  while (fxIsBusy()) {
    delay(5);
    if (millis() - start > 6000UL) break;
  }
  delay(30);
}

void fxPulseOD(int pin, unsigned long blockMs) {
  fxWaitReady();
  unsigned long now = millis();
  if ((now - lastFxAt) < FX_GAP_MS) delay(FX_GAP_MS - (now - lastFxAt));
  pinMode(pin, OUTPUT);
  digitalWrite(pin, LOW);
  delay(FX_PULSE_MS);
  pinMode(pin, INPUT);
  lastFxAt = millis();
  unsigned long candidate = lastFxAt + blockMs;
  if (candidate > soundBusyUntil) soundBusyUntil = candidate;
}

void fxIntro()        { fxPulseOD(FX_T0, BLOCK_LONG); }
void fxP1Blip()       { fxPulseOD(FX_T1, BLOCK_SHORT); }
void fxP2Bloop()      { fxPulseOD(FX_T2, BLOCK_SHORT); }
void fxStartFanfare() { fxPulseOD(FX_T3, BLOCK_MED); }
void fxWinP1()        { fxPulseOD(FX_T4, BLOCK_LONG); }
void fxWinP2()        { fxPulseOD(FX_T5, BLOCK_LONG); }
void fxDraw()         { fxPulseOD(FX_T6, BLOCK_LONG); }

// ===================== Helpers =====================
void seedRNG(){ randomSeed(analogRead(A6) ^ millis()); }

void preTurnCue(){
  if (mode != GAME || gameOver) return;
  if (currentPlayer == 1) fxP1Blip(); else fxP2Bloop();
}

void updateLEDs(){
  for (int i=0;i<9;i++){
    int pix = ledMap[i];
    if (board[i]==0)      strip.setPixelColor(pix, C_WHITE());
    else if (board[i]==1) strip.setPixelColor(pix, C_RED());
    else                  strip.setPixelColor(pix, C_GREEN());
  }
  strip.show();
}

bool checkWin(int p){
  const int w[8][3]={{0,1,2},{3,4,5},{6,7,8},{0,3,6},{1,4,7},{2,5,8},{0,4,8},{2,4,6}};
  for(int i=0;i<8;i++) if(board[w[i][0]]==p && board[w[i][1]]==p && board[w[i][2]]==p) return true;
  return false;
}
bool checkDraw(){ for(int i=0;i<9;i++) if(board[i]==0) return false; return true; }

void flashColor(uint32_t color){
  for(int k=0;k<4;k++){
    for(int j=0;j<9;j++) strip.setPixelColor(ledMap[j], color);
    strip.show(); delay(200);
    for(int j=0;j<9;j++) strip.setPixelColor(ledMap[j], C_OFF());
    strip.show(); delay(150);
  }
  updateLEDs();
}

// ===================== Modes =====================
void startGame(){
  for(int i=0;i<9;i++) board[i]=0;
  currentPlayer=1; gameOver=false; mode=GAME;
  lastActivityMs = millis();
  updateLEDs();
  fxStartFanfare();
  delay(350);
  preTurnCue();
}

void startDemo(){
  for(int i=0;i<9;i++) board[i]=0;
  currentPlayer=1; gameOver=false; mode=DEMO;
  lastDemoMoveMs = millis();
  demoGameOverAt = 0;
  updateLEDs();
  fxIntro();
}

void autoRestartAfterEndIfNeeded(){
  if (mode == GAME) {
    delay(POST_END_PAUSE_MS);
    startGame();
  } else {
    demoGameOverAt = millis();
  }
}

void handleMove(int index){
  if(index<0 || index>8 || board[index]!=0 || gameOver) return;
  board[index]=currentPlayer;
  updateLEDs();
  if(checkWin(currentPlayer)){
    gameOver=true; flashColor(currentPlayer==1?C_RED():C_GREEN());
    if(currentPlayer==1) fxWinP1(); else fxWinP2();
    autoRestartAfterEndIfNeeded();
  }else if(checkDraw()){
    gameOver=true; flashColor(C_WHITE()); fxDraw();
    autoRestartAfterEndIfNeeded();
  }else{
    currentPlayer = (currentPlayer==1)?2:1;
    delay(120);
    preTurnCue();
  }
}

void demoMakeRandomMove(){
  if(gameOver) return;
  int empty[9], n=0; for(int i=0;i<9;i++) if(board[i]==0) empty[n++]=i;
  if(n==0){ gameOver=true; flashColor(C_WHITE()); fxDraw(); autoRestartAfterEndIfNeeded(); return; }
  int pick = empty[random(n)];
  handleMove(pick);
}

// Validate that exactly one button is held LOW during a short window
int validateSinglePressed(unsigned long ms){
  unsigned long start = millis();
  int candidate = -1;
  while(millis() - start < ms){
    int count=0, last=-1;
    for(int i=0;i<9;i++){
      if(digitalRead(buttonPins[i])==LOW){
        count++; last=i;
      }
    }
    if(count==1){
      if(candidate==-1) candidate=last;
      else if(candidate!=last) return -1; // changed which button → invalid
    }else{
      return -1; // 0 or >1 pressed during window
    }
    delay(1);
  }
  return candidate;
}

// Read one-at-a-time, anti-ghosting input (GAME or DEMO)
int readAntiGhostingButton(){
  // Wait for any press
  for(int i=0;i<9;i++){
    if(digitalRead(buttonPins[i])==LOW){
      // check cooldowns
      unsigned long now = millis();
      if(now < btnCooldownUntil[i]) return -1;
      // validate single press
      int v = validateSinglePressed(VALIDATE_MS);
      if(v >= 0){
        // set cooldown for all buttons to enforce one-at-a-time
        for(int k=0;k<9;k++) btnCooldownUntil[k] = now + COOLDOWN_MS;
        // block until all released
        while(anyButtonDown()) delay(1);
        return v;
      }else{
        // block until all released to avoid chatter
        while(anyButtonDown()) delay(1);
        return -1;
      }
    }
  }
  return -1;
}

// ===================== Setup / Loop =====================
void setup(){
  strip.begin(); strip.setBrightness(50); strip.show();
  for(int i=0;i<9;i++){ pinMode(buttonPins[i], INPUT_PULLUP); }
  pinMode(RESET_BUTTON, INPUT_PULLUP);
  fxSetup();
  seedRNG();
  startGame();
}

void loop(){
  unsigned long now = millis();
  if (fxIsBusy()) {
    if (mode == DEMO) {
      if((now - lastDemoMoveMs) >= DEMO_MOVE_MS){
        lastDemoMoveMs = now;
        if(!gameOver) demoMakeRandomMove();
      }
      if(gameOver && demoGameOverAt != 0 && (now - demoGameOverAt) >= POST_END_PAUSE_MS){
        startDemo();
      }
    }
    return;
  }

  // Reset
  bool resetLevel = digitalRead(RESET_BUTTON);
  if(resetLevel != lastResetLevel) lastResetChange = now;
  if((now - lastResetChange) > DEBOUNCE_MS && resetLevel==LOW && lastResetLevel==HIGH){
    delay(RESET_HOLD_MS);
    if(digitalRead(RESET_BUTTON)==LOW) startGame();
  }
  lastResetLevel = resetLevel;

  if(mode==GAME){
    int idx = readAntiGhostingButton();
    if(idx >= 0){
      handleMove(idx);
      lastActivityMs = now;
    }
    if(!gameOver && (now - lastActivityMs) >= IDLE_TIMEOUT_MS){ startDemo(); }
  }else{
    int idx = readAntiGhostingButton();
    if(idx >= 0){ startGame(); return; } // any press exits demo
    if((now - lastDemoMoveMs) >= DEMO_MOVE_MS){
      lastDemoMoveMs = now;
      if(!gameOver) demoMakeRandomMove();
    }
    if(gameOver && demoGameOverAt != 0 && (now - demoGameOverAt) >= POST_END_PAUSE_MS){
      startDemo();
    }
  }
}
