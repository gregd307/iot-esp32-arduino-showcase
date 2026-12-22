\
/*
  Space Invaders LED Demo (5x10 NeoPixel) v4
  - Slower gun movement (gunSpeedN=3)
  - Uses toneAC for audio (balanced square wave, louder & cleaner)
  - Pause-on-bounce invaders
  - Missile flash row 3 only
*/

#include <Adafruit_NeoPixel.h>
#include <toneAC.h>

#define LED_PIN       6
#define ROWS          5
#define COLS          10
#define NUM_PIXELS    (ROWS * COLS)
#define BRIGHTNESS    40
#define SERPENTINE    1

#define COLOR_BG      0, 0, 0
#define COLOR_INV     0, 255, 0
#define COLOR_GUN     255, 255, 255
#define COLOR_MISSILE 255, 0, 0

// --- Timings ---
const uint16_t stepDelayMs   = 280;   // slower invader step speed
const uint8_t  fireEveryN    = 3;
const uint8_t  gunSpeedN     = 3;     // slower gun movement
const uint8_t  invSpeedN     = 1;
const uint8_t  enemyCheckEveryN = 6;
const uint8_t  enemyHitChance   = 6;
const uint8_t  gunHitFlashFrames   = 4;
const uint8_t  shipHitFlashFrames  = 4;
const uint8_t  endFlashCycles      = 6;
const uint16_t endFlashDelayMs     = 140;

// State
bool inv[3][COLS];
uint8_t expTimer[3][COLS];
int8_t  invDir = +1;
uint8_t invStepCounter=0;
uint8_t gunCol=0; int8_t gunDir=+1; uint8_t gunStepCounter=0; uint8_t gunLives=3;
bool showMissile=false; uint8_t fireCounter=0; uint8_t enemyCheckCounter=0;
enum GameState { PLAYING, WIN_FLASH, LOSE_FLASH } state=PLAYING;
uint8_t gunHitFlashCount=0; uint8_t endFlashCount=0; bool endFlashOn=false; unsigned long lastEndFlashMs=0;

// --- Sound (toneAC) ---
// Lower frequencies for invader march (arcade-like thuds)
const uint16_t INV_STEP_FREQS[4] = {80, 72, 65, 60}; 

void playMarchStep(uint8_t step) {
  uint16_t f = INV_STEP_FREQS[step & 0x03];
  toneAC(f, 6, 120); // freq, volume(0-10), duration ms
}

void playFire() {
  toneAC(2200, 10, 30);
  delay(30);
  toneAC(1400, 10, 40);
}

void playHit() {
  // pseudo-random crunchy burst
  for (uint8_t i=0;i<8;i++) {
    uint16_t f = random(100, 800);
    uint16_t d = random(12, 24);
    toneAC(f, 9, d);
    delay(d);
  }
}

void playStart() {
  toneAC(440, 8, 80); delay(80);
  toneAC(523, 8, 80); delay(100);
}

void playWin() {
  toneAC(494, 8, 90); delay(100);
  toneAC(659, 8, 110); delay(120);
  toneAC(988, 9, 120); delay(140);
}

void playLose() {
  toneAC(349, 8, 120); delay(130);
  toneAC(294, 8, 120); delay(130);
  toneAC(233, 8, 160); delay(160);
}

// --- Utils ---
Adafruit_NeoPixel strip(NUM_PIXELS, LED_PIN, NEO_GRB + NEO_KHZ800);

uint16_t idx(uint8_t r,uint8_t c){if(SERPENTINE){if(r%2==0)return r*COLS+c;else return r*COLS+(COLS-1-c);}return r*COLS+c;}
void setPixel(uint8_t r,uint8_t c,uint8_t R,uint8_t G,uint8_t B){strip.setPixelColor(idx(r,c),strip.Color(R,G,B));}
void clearStrip(){for(uint16_t i=0;i<NUM_PIXELS;i++)strip.setPixelColor(i,0);}
void seedRandom(){randomSeed(analogRead(A0)^micros());}
void initInvaders(){for(uint8_t r=0;r<3;r++)for(uint8_t c=0;c<COLS;c++){inv[r][c]=(c<5);expTimer[r][c]=0;}invDir=+1;}
void resetGame(bool s=true){initInvaders();gunCol=0;gunDir=+1;gunLives=3;showMissile=false;fireCounter=0;enemyCheckCounter=0;invStepCounter=0;gunStepCounter=0;gunHitFlashCount=0;endFlashCount=0;endFlashOn=false;state=PLAYING;if(s)playStart();}

// --- Render ---
void drawPlaying(){clearStrip();for(uint8_t r=0;r<3;r++){for(uint8_t c=0;c<COLS;c++){if(expTimer[r][c]>0)setPixel(r,c,COLOR_MISSILE);else if(inv[r][c])setPixel(r,c,COLOR_INV);}}if(showMissile)setPixel(3,gunCol,COLOR_MISSILE);if(gunHitFlashCount>0)setPixel(4,gunCol,COLOR_MISSILE);else setPixel(4,gunCol,COLOR_GUN);strip.show();}
void drawEndFlash(uint8_t R,uint8_t G,uint8_t B){clearStrip();if(endFlashOn){for(uint8_t r=0;r<ROWS;r++)for(uint8_t c=0;c<COLS;c++)setPixel(r,c,R,G,B);}strip.show();}

// --- Logic ---
bool anyInvaderInCol(uint8_t col){for(uint8_t r=0;r<3;r++)if(inv[r][col])return true;return false;}
bool allInvadersGone(){for(uint8_t r=0;r<3;r++)for(uint8_t c=0;c<COLS;c++)if(inv[r][c])return false;return true;}

void moveGun(){gunStepCounter++;if(gunStepCounter<gunSpeedN)return;gunStepCounter=0;if((gunDir>0&&gunCol==COLS-1)||(gunDir<0&&gunCol==0))gunDir=-gunDir;gunCol+=gunDir;}
void moveInvaders(){invStepCounter++;if(invStepCounter<invSpeedN)return;invStepCounter=0;int8_t minC=COLS,maxC=-1;for(uint8_t r=0;r<3;r++){for(uint8_t c=0;c<COLS;c++){if(inv[r][c]){if(c<minC)minC=c;if(c>maxC)maxC=c;}}}if(maxC<0)return;if((invDir>0&&maxC==COLS-1)||(invDir<0&&minC==0)){invDir=-invDir;return;}if(invDir>0){for(uint8_t r=0;r<3;r++){for(int c=COLS-1;c>=0;c--){inv[r][c]=(c>0)?inv[r][c-1]:false;}}}else{for(uint8_t r=0;r<3;r++){for(uint8_t c=0;c<COLS;c++){inv[r][c]=(c<COLS-1)?inv[r][c+1]:false;}}}playMarchStep(random(4));}
void decrementExplosions(){for(uint8_t r=0;r<3;r++)for(uint8_t c=0;c<COLS;c++)if(expTimer[r][c]>0)expTimer[r][c]--;}
void fireMissileAndResolve(){showMissile=true;playFire();uint8_t candidates[3];uint8_t n=0;for(uint8_t r=0;r<3;r++)if(inv[r][gunCol])candidates[n++]=r;if(n>0){uint8_t rPick=candidates[random(0,n)];inv[rPick][gunCol]=false;expTimer[rPick][gunCol]=shipHitFlashFrames;playHit();}}
void maybeEnemyHitGun(){enemyCheckCounter++;if(enemyCheckCounter<enemyCheckEveryN)return;enemyCheckCounter=0;if(!anyInvaderInCol(gunCol))return;if(random(enemyHitChance)==0){gunLives=(gunLives>0)?gunLives-1:0;gunHitFlashCount=gunHitFlashFrames;gunCol=0;gunDir=+1;playHit();}}

// --- Arduino ---
void setup(){strip.begin();strip.setBrightness(BRIGHTNESS);strip.show();seedRandom();resetGame(true);}
void loop(){switch(state){case PLAYING:{moveInvaders();moveGun();fireCounter++;if(fireCounter>=fireEveryN){fireCounter=0;fireMissileAndResolve();}else{showMissile=false;}maybeEnemyHitGun();if(gunHitFlashCount>0)gunHitFlashCount--;decrementExplosions();if(allInvadersGone()){state=WIN_FLASH;endFlashCount=0;endFlashOn=false;lastEndFlashMs=0;playWin();}else if(gunLives==0){state=LOSE_FLASH;endFlashCount=0;endFlashOn=false;lastEndFlashMs=0;playLose();}drawPlaying();delay(stepDelayMs);}break;case WIN_FLASH:{unsigned long now=millis();if(now-lastEndFlashMs>=endFlashDelayMs){lastEndFlashMs=now;endFlashOn=!endFlashOn;if(endFlashOn)endFlashCount++;}drawEndFlash(255,255,255);if(endFlashCount>=endFlashCycles)resetGame(true);}break;case LOSE_FLASH:{unsigned long now=millis();if(now-lastEndFlashMs>=endFlashDelayMs){lastEndFlashMs=now;endFlashOn=!endFlashOn;if(endFlashOn)endFlashCount++;}drawEndFlash(COLOR_INV);if(endFlashCount>=endFlashCycles)resetGame(true);}break;}}
