
#include <Adafruit_NeoPixel.h>

#define LED_PIN    6
#define LED_COUNT  9
Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);

const int ledMap[9] = {0, 1, 2, 5, 4, 3, 6, 7, 8};

inline uint32_t C_WHITE() { return strip.Color(255, 255, 255); }
inline uint32_t C_RED()   { return strip.Color(255,   0,   0); }
inline uint32_t C_GREEN() { return strip.Color(  0, 255,   0); }
inline uint32_t C_OFF()   { return strip.Color(  0,   0,   0); }

const int buttonPins[9] = {2, 3, 4, 5, 7, 8, 11, 12, A1};
#define RESET_BUTTON A0

#define FX_T0 9
#define FX_T1 10
#define FX_T2 13
#define FX_T3 A2
#define FX_T4 A3
#define FX_T5 A4
#define FX_T6 A5

void fxSetup() {
  pinMode(FX_T0, OUTPUT); digitalWrite(FX_T0, HIGH);
  pinMode(FX_T1, OUTPUT); digitalWrite(FX_T1, HIGH);
  pinMode(FX_T2, OUTPUT); digitalWrite(FX_T2, HIGH);
  pinMode(FX_T3, OUTPUT); digitalWrite(FX_T3, HIGH);
  pinMode(FX_T4, OUTPUT); digitalWrite(FX_T4, HIGH);
  pinMode(FX_T5, OUTPUT); digitalWrite(FX_T5, HIGH);
  pinMode(FX_T6, OUTPUT); digitalWrite(FX_T6, HIGH);
}
void fxPulse(int pin, unsigned long ms = 80) { digitalWrite(pin, LOW); delay(ms); digitalWrite(pin, HIGH); }
void fxIntro()        { fxPulse(FX_T0); }
void fxP1Blip()       { fxPulse(FX_T1); }
void fxP2Bloop()      { fxPulse(FX_T2); }
void fxStartFanfare() { fxPulse(FX_T3); }
void fxWinP1()        { fxPulse(FX_T4); }
void fxWinP2()        { fxPulse(FX_T5); }
void fxDraw()         { fxPulse(FX_T6); }

const unsigned long IDLE_TIMEOUT_MS = 120000UL;
const unsigned long DEMO_MOVE_MS    = 700UL;
const unsigned long DEBOUNCE_MS     = 40UL;

enum Mode { GAME, DEMO };
Mode mode = GAME;

int  board[9];
int  currentPlayer = 1;
bool gameOver = false;

unsigned long lastActivityMs = 0;
unsigned long lastDemoMoveMs = 0;

unsigned long lastBtnChange[9] = {0};
bool          lastBtnLevel[9]  = {1};
bool          btnLatched[9]    = {0};

unsigned long lastResetChange = 0;
bool          lastResetLevel  = 1;

void seedRNG(){ randomSeed(analogRead(A6) ^ millis()); }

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
    strip.show(); delay(220);
    for(int j=0;j<9;j++) strip.setPixelColor(ledMap[j], C_OFF());
    strip.show(); delay(180);
  }
  updateLEDs();
}

void startGame(){
  for(int i=0;i<9;i++) board[i]=0;
  currentPlayer=1; gameOver=false; mode=GAME;
  lastActivityMs = millis();
  updateLEDs();
  fxStartFanfare();
  Serial.println("Start GAME mode");
}
void startDemo(){
  for(int i=0;i<9;i++) board[i]=0;
  currentPlayer=1; gameOver=false; mode=DEMO;
  lastDemoMoveMs = millis();
  updateLEDs();
  fxIntro();
  Serial.println("Start DEMO mode");
}
void handleMove(int index){
  if(index<0 || index>8 || board[index]!=0 || gameOver) return;
  board[index]=currentPlayer;
  if(currentPlayer==1) fxP1Blip(); else fxP2Bloop();
  updateLEDs();
  if(checkWin(currentPlayer)){
    gameOver=true; flashColor(currentPlayer==1?C_RED():C_GREEN());
    if(currentPlayer==1) fxWinP1(); else fxWinP2();
  }else if(checkDraw()){
    gameOver=true; flashColor(C_WHITE()); fxDraw();
  }else{
    currentPlayer = (currentPlayer==1)?2:1;
  }
}
void demoMakeRandomMove(){
  if(gameOver) return;
  int empty[9], n=0; for(int i=0;i<9;i++) if(board[i]==0) empty[n++]=i;
  if(n==0){ gameOver=true; flashColor(C_WHITE()); fxDraw(); return; }
  int pick = empty[random(n)];
  handleMove(pick);
}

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

  bool resetLevel = digitalRead(RESET_BUTTON);
  if(resetLevel != lastResetLevel) lastResetChange = now;
  if((now - lastResetChange) > DEBOUNCE_MS && resetLevel==LOW && lastResetLevel==HIGH){
    Serial.println("Reset → new game");
    startGame();
  }
  lastResetLevel = resetLevel;

  if(mode==GAME){
    bool anyPress=false;
    for(int i=0;i<9;i++){
      bool lvl = digitalRead(buttonPins[i]); // PULLUP: LOW = pressed
      if(lvl != lastBtnLevel[i]) lastBtnChange[i]=now;
      if((now - lastBtnChange[i]) > DEBOUNCE_MS){
        if(lvl==LOW && !btnLatched[i]){ btnLatched[i]=true; anyPress=true; handleMove(i); }
        else if(lvl==HIGH){ btnLatched[i]=false; }
      }
      lastBtnLevel[i]=lvl;
    }
    if(anyPress) lastActivityMs=now;
    if(!gameOver && (now - lastActivityMs) >= IDLE_TIMEOUT_MS){ startDemo(); }
  }else{
    if((now - lastDemoMoveMs) >= DEMO_MOVE_MS){
      lastDemoMoveMs = now;
      if(!gameOver) demoMakeRandomMove();
      else{
        static unsigned long demoEndAt=0;
        if(demoEndAt==0) demoEndAt = now;
        if((now - demoEndAt) > 1000UL){ demoEndAt=0; startDemo(); }
      }
    }
  }
}
