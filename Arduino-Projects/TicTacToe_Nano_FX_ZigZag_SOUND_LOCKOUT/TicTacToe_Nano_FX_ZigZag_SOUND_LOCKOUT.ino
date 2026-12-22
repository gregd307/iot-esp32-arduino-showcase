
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
inline uint32_t C_RED()   { return strip.Color(255,   0,   0); }
inline uint32_t C_GREEN() { return strip.Color(  0, 255,   0); }
inline uint32_t C_OFF()   { return strip.Color(  0,   0,   0); }

// Buttons (row-major) + reset
const int buttonPins[9] = {2, 3, 4, 5, 7, 8, 11, 12, A1};
#define RESET_BUTTON A0

// ===================== FX Sound Board (Open-Drain Triggers) =====================
// Nano pins -> FX trigger inputs (T00..T06). Idle = INPUT (hi-Z), Trigger = OUTPUT LOW.
#define FX_T0 9    // T00.WAV  “Shall we play a game?”
#define FX_T1 10   // T01.WAV  P1 blip (cue before turn)
#define FX_T2 13   // T02.WAV  P2 bloop (cue before turn)
#define FX_T3 A2   // T03.WAV  Start fanfare
#define FX_T4 A3   // T04.WAV  Win P1 (red)
#define FX_T5 A4   // T05.WAV  Win P2 (green)
#define FX_T6 A5   // T06.WAV  Draw (cat’s game)

const int fxPins[7] = {FX_T0, FX_T1, FX_T2, FX_T3, FX_T4, FX_T5, FX_T6};

// Pulse timing & enforced gap between triggers
const unsigned long FX_PULSE_MS = 180;
const unsigned long FX_GAP_MS   = 300;
unsigned long lastFxAt = 0;

// ---- Sound lockout: ignore ALL buttons while a sound is playing ----
unsigned long soundBusyUntil = 0;
// sensible defaults (tune to your actual clip lengths)
const unsigned long BLOCK_SHORT = 300;   // blip/bloop
const unsigned long BLOCK_MED   = 1200;  // fanfare
const unsigned long BLOCK_LONG  = 2000;  // intro voice / win / draw

void fxSetup() {
  for (int i=0;i<7;i++) pinMode(fxPins[i], INPUT); // hi-Z idle
}

// Pulse + set lockout (open-drain style)
void fxPulseOD(int pin, unsigned long blockMs) {
  unsigned long now = millis();
  if ((now - lastFxAt) < FX_GAP_MS) delay(FX_GAP_MS - (now - lastFxAt));
  pinMode(pin, OUTPUT);
  digitalWrite(pin, LOW);
  delay(FX_PULSE_MS);
  pinMode(pin, INPUT); // release back to hi-Z
  lastFxAt = millis();
  // extend lockout, do not shorten an existing longer block
  unsigned long candidate = lastFxAt + blockMs;
  if (candidate > soundBusyUntil) soundBusyUntil = candidate;
}

void fxIntro()        { fxPulseOD(FX_T0, BLOCK_LONG); }   // “Shall we play a game?”
void fxP1Blip()       { fxPulseOD(FX_T1, BLOCK_SHORT); }  // cue P1 turn
void fxP2Bloop()      { fxPulseOD(FX_T2, BLOCK_SHORT); }  // cue P2 turn
void fxStartFanfare() { fxPulseOD(FX_T3, BLOCK_MED); }
void fxWinP1()        { fxPulseOD(FX_T4, BLOCK_LONG); }
void fxWinP2()        { fxPulseOD(FX_T5, BLOCK_LONG); }
void fxDraw()         { fxPulseOD(FX_T6, BLOCK_LONG); }

// ===================== Timing =====================
const unsigned long IDLE_TIMEOUT_MS = 60000UL; // 2 minutes to DEMO
const unsigned long DEMO_MOVE_MS    = 1400UL;   // slower demo
const unsigned long DEBOUNCE_MS     = 45UL;
const unsigned long RESET_HOLD_MS   = 30UL;
const unsigned long POST_END_PAUSE_MS = 1200UL; // pause before auto-restart

// ===================== State =====================
enum Mode { GAME, DEMO };
Mode mode = GAME;

int  board[9];                 // 0 empty, 1 (red), 2 (green)
int  currentPlayer = 1;
bool gameOver = false;

unsigned long lastActivityMs = 0;
unsigned long lastDemoMoveMs = 0;
unsigned long demoGameOverAt = 0; // for timed restart in DEMO

unsigned long lastBtnChange[9] = {0};
bool          lastBtnLevel[9]  = {1};
bool          btnLatched[9]    = {0};

unsigned long lastResetChange = 0;
bool          lastResetLevel  = 1;

// ===================== Helpers =====================
void seedRNG(){ randomSeed(analogRead(A6) ^ millis()); }

void preTurnCue(){
  // Play turn cue BEFORE the player's move (only in GAME mode)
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
  fxStartFanfare();           // play fanfare BEFORE each game
  delay(350);                 // small gap before cue
  preTurnCue();               // cue first player
  Serial.println(F("[MODE] GAME start"));
}

void startDemo(){
  for(int i=0;i<9;i++) board[i]=0;
  currentPlayer=1; gameOver=false; mode=DEMO;
  lastDemoMoveMs = millis();
  demoGameOverAt = 0;
  updateLEDs();
  fxIntro(); // “Shall we play a game?”
  Serial.println(F("[MODE] DEMO start"));
}

void autoRestartAfterEndIfNeeded(bool wasWin, bool wasDraw){
  if (mode == GAME) {
    // Auto-reset after WIN or DRAW in GAME mode
    delay(POST_END_PAUSE_MS);
    startGame();
  } else {
    // DEMO mode: schedule a new demo round after a short pause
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
    Serial.print(F("[GAME] Player ")); Serial.print(currentPlayer); Serial.println(F(" wins"));
    autoRestartAfterEndIfNeeded(true, false);
  }else if(checkDraw()){
    gameOver=true; flashColor(C_WHITE()); fxDraw();
    Serial.println(F("[GAME] Draw"));
    autoRestartAfterEndIfNeeded(false, true);
  }else{
    currentPlayer = (currentPlayer==1)?2:1;
    delay(120); // brief gap after LEDs update
    preTurnCue(); // cue next player BEFORE their turn
  }
}

// Demo makes random legal moves
void demoMakeRandomMove(){
  if(gameOver) return;
  int empty[9], n=0; for(int i=0;i<9;i++) if(board[i]==0) empty[n++]=i;
  if(n==0){ gameOver=true; flashColor(C_WHITE()); fxDraw(); autoRestartAfterEndIfNeeded(false, true); return; }
  int pick = empty[random(n)];
  handleMove(pick);
}

// ===================== Setup / Loop =====================
void setup(){
  Serial.begin(9600);
  strip.begin(); strip.setBrightness(50); strip.show();
  for(int i=0;i<9;i++){ pinMode(buttonPins[i], INPUT_PULLUP); }
  pinMode(RESET_BUTTON, INPUT_PULLUP);
  fxSetup();
  seedRNG();
  startGame();
}

void loop(){
  unsigned long now = millis();

  // If a sound is still playing, ignore ALL button input until it finishes
  if (now < soundBusyUntil) {
    // Still allow demo AI & timers to run; we only block human buttons.
    if (mode == DEMO) {
      // Demo auto-play (slower) continues
      if((now - lastDemoMoveMs) >= DEMO_MOVE_MS){
        lastDemoMoveMs = now;
        if(!gameOver) demoMakeRandomMove();
      }
      // If a demo game has ended, auto-start a fresh demo after a short pause
      if(gameOver && demoGameOverAt != 0 && (now - demoGameOverAt) >= POST_END_PAUSE_MS){
        startDemo();
      }
    }
    return; // skip reading reset + move buttons while sound is busy
  }

  // Reset button (debounced, active LOW): always resets to a new GAME
  bool resetLevel = digitalRead(RESET_BUTTON);
  static unsigned long lastResetChange = 0;
  static bool lastResetLevel = 1;
  if(resetLevel != lastResetLevel) lastResetChange = now;
  if((now - lastResetChange) > DEBOUNCE_MS && resetLevel==LOW && lastResetLevel==HIGH){
    delay(RESET_HOLD_MS);
    if(digitalRead(RESET_BUTTON)==LOW){
      Serial.println(F("[RESET] New game"));
      startGame();
    }
  }
  lastResetLevel = resetLevel;

  if(mode==GAME){
    bool anyPress=false;
    for(int i=0;i<9;i++){
      bool lvl = digitalRead(buttonPins[i]); // PULLUP: LOW = pressed
      static unsigned long lastBtnChangeLocal[9] = {0};
      static bool lastBtnLevelLocal[9] = {1};
      static bool btnLatchedLocal[9] = {0};
      if(lvl != lastBtnLevelLocal[i]) lastBtnChangeLocal[i]=now;
      if((now - lastBtnChangeLocal[i]) > DEBOUNCE_MS){
        if(lvl==LOW && !btnLatchedLocal[i]){ btnLatchedLocal[i]=true; anyPress=true; handleMove(i); }
        else if(lvl==HIGH){ btnLatchedLocal[i]=false; }
      }
      lastBtnLevelLocal[i]=lvl;
    }
    if(anyPress) lastActivityMs=now;
    if(!gameOver && (now - lastActivityMs) >= IDLE_TIMEOUT_MS){ startDemo(); }
  }else{ // DEMO
    // Any button press exits DEMO and resumes regular play immediately
    for(int i=0;i<9;i++){
      bool lvl = digitalRead(buttonPins[i]);
      static unsigned long lastBtnChangeLocal[9] = {0};
      static bool lastBtnLevelLocal[9] = {1};
      static bool btnLatchedLocal[9] = {0};
      if(lvl != lastBtnLevelLocal[i]) lastBtnChangeLocal[i]=now;
      if((now - lastBtnChangeLocal[i]) > DEBOUNCE_MS){
        if(lvl==LOW && !btnLatchedLocal[i]){
          btnLatchedLocal[i]=true;
          Serial.println(F("[DEMO] Button press -> GAME"));
          startGame();
          return;
        } else if(lvl==HIGH){ btnLatchedLocal[i]=false; }
      }
      lastBtnLevelLocal[i]=lvl;
    }

    // Demo auto-play (slower)
    if((now - lastDemoMoveMs) >= DEMO_MOVE_MS){
      lastDemoMoveMs = now;
      if(!gameOver) demoMakeRandomMove();
    }

    // If a demo game has ended, auto-start a fresh demo after a short pause
    if(gameOver && demoGameOverAt != 0 && (now - demoGameOverAt) >= POST_END_PAUSE_MS){
      startDemo();
    }
  }
}
