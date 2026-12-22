#include <Adafruit_NeoPixel.h>
#include <SoftwareSerial.h>
#include "DFRobotDFPlayerMini.h"

#define LED_PIN          6
#define NUM_LEDS         15
#define ACTIVE_LEDS      10
Adafruit_NeoPixel strip(NUM_LEDS, LED_PIN, NEO_RGB + NEO_KHZ800);

const uint8_t GOLD_R=255,GOLD_G=180,GOLD_B=20;
const uint8_t BLUE_R=20,BLUE_G=60,BLUE_B=255;

const uint8_t BG_BRIGHTNESS=28,PULSE_MIN_BRIGHT=60,PULSE_MAX_BRIGHT=255;
const uint16_t START_PERIOD_MS=800,END_PERIOD_MS=120; const uint8_t PULSE_STEPS=9;
const uint16_t RUN_STEP_MS=70,TRAIL_FADE_MS=400;

uint8_t trailLevel[ACTIVE_LEDS]={0}; uint32_t lastTrailUpdateMs=0;
const uint8_t BREATH_MIN=10,BREATH_MAX=140; const uint16_t BREATH_PERIOD_MS=2400;
const uint8_t BLINK_LEVEL=255; const uint16_t BLINK_MIN_MS=90,BLINK_MAX_MS=180,BLINK_GAP_MIN_MS=800,BLINK_GAP_MAX_MS=5000;
const uint8_t BLUE_BG_FLOOR=12;
const bool ANIMATE_ONLY_WHEN_PLAYING=true;

enum Mode{ACCEL_PULSE,RUN_DOWN}; Mode mode=ACCEL_PULSE;
uint8_t pulseStep=0; uint32_t pulseStartMs=0; uint8_t runIndex=1; uint32_t nextRunStep=0;

struct BlueState{float phase; bool blinkActive; uint32_t blinkEndAt,nextBlinkAt;} blue[NUM_LEDS-ACTIVE_LEDS];

static inline uint32_t scaledColor(uint8_t r,uint8_t g,uint8_t b,uint8_t s){
  uint16_t R=(uint16_t)r*s/255, G=(uint16_t)g*s/255, B=(uint16_t)b*s/255;
  return strip.gamma32(strip.Color(R,G,B));
}
static inline uint16_t pulsePeriodForStep(uint8_t step){
  if(PULSE_STEPS<=1) return END_PERIOD_MS;
  uint16_t span=START_PERIOD_MS-END_PERIOD_MS, drop=span/(PULSE_STEPS-1);
  uint16_t p=START_PERIOD_MS-(uint16_t)step*drop; return (p<END_PERIOD_MS)?END_PERIOD_MS:p;
}
static inline uint32_t randBetween(uint16_t lo,uint16_t hi){ return lo+(uint32_t)random(hi-lo+1); }
void fadeTrail(uint32_t now){
  uint32_t dt=now-lastTrailUpdateMs; if(!dt) return;
  uint16_t dec=(uint16_t)((255UL*dt)/TRAIL_FADE_MS); if(dec){
    for(uint8_t i=0;i<ACTIVE_LEDS;i++) trailLevel[i]=(trailLevel[i]>dec)?(trailLevel[i]-dec):0;
    lastTrailUpdateMs=now;
  }
}
void resetSequence(uint32_t now){ mode=ACCEL_PULSE; pulseStep=0; pulseStartMs=now; runIndex=1; for(uint8_t i=0;i<ACTIVE_LEDS;i++) trailLevel[i]=0; }

// AUDIO (BUSY on D2) + guards
const uint8_t DF_RX=10, DF_TX=11, BUSY_PIN=2;
const bool INVERT_BUSY=false;
SoftwareSerial dfSerial(DF_RX,DF_TX); DFRobotDFPlayerMini df;
const uint8_t FOLDER_NUM=1, FIRST_TRACK=1, LAST_TRACK=3, START_VOLUME=25;
uint8_t currentTrack=FIRST_TRACK; bool dfReady=false;
bool busyPrev=true; uint32_t busyChangeAt=0; const uint16_t BUSY_DEBOUNCE_MS=80;
uint32_t lastPlayCmdMs=0, trackStartMs=0; const uint16_t REPLAY_GUARD_MS=1000, FINISH_VALID_MS=1500;

inline bool rawBusy(){ return digitalRead(BUSY_PIN); }
inline bool isBusyIdleRaw(bool raw){ bool lvl=raw ^ INVERT_BUSY; return (lvl==HIGH); }
inline bool isPlayingRaw(bool raw){ return !isBusyIdleRaw(raw); }

void playCurrentGuarded(){
  uint32_t now=millis(); if(now-lastPlayCmdMs<REPLAY_GUARD_MS) return;
  df.playFolder(FOLDER_NUM,currentTrack); lastPlayCmdMs=now; trackStartMs=now;
}
void nextTrackLooping(){ currentTrack=(currentTrack>=LAST_TRACK)?FIRST_TRACK:(currentTrack+1); playCurrentGuarded(); }
bool initDF(){
  dfSerial.begin(9600); delay(1000);
  if(!df.begin(dfSerial)) return false;
  df.setTimeOut(1000); df.outputDevice(DFPLAYER_DEVICE_SD); df.volume(START_VOLUME); df.EQ(DFPLAYER_EQ_NORMAL);
  delay(200); currentTrack=FIRST_TRACK; playCurrentGuarded(); return true;
}

void setup(){
  strip.begin(); strip.show(); randomSeed(analogRead(A0));
  uint32_t now=millis(); resetSequence(now); lastTrailUpdateMs=now;
  for(uint8_t i=0;i<(NUM_LEDS-ACTIVE_LEDS);i++){ blue[i].phase=(i/5.0f); blue[i].blinkActive=false; blue[i].blinkEndAt=0; blue[i].nextBlinkAt=now+randBetween(BLINK_GAP_MIN_MS,BLINK_GAP_MAX_MS); }
  pinMode(BUSY_PIN,INPUT_PULLUP); busyPrev=rawBusy(); dfReady=initDF();
}

void loop(){
  uint32_t now=millis();
  if(!dfReady){ static uint32_t lastTry=0; if(now-lastTry>2000){ lastTry=now; dfReady=initDF(); } }
  else{
    bool rb=rawBusy();
    if(rb!=busyPrev && (now-busyChangeAt>BUSY_DEBOUNCE_MS)){
      busyChangeAt=now;
      bool wasIdle=isBusyIdleRaw(busyPrev), nowIdle=isBusyIdleRaw(rb);
      bool wasPlay=!wasIdle, nowPlay=!nowIdle;
      if(wasIdle && nowPlay) resetSequence(now);
      if(wasPlay && nowIdle){
        if(now-trackStartMs>=FINISH_VALID_MS) nextTrackLooping();
      }
      busyPrev=rb;
    }
  }

  static bool wasPlaying=false;
  bool playing=(!ANIMATE_ONLY_WHEN_PLAYING) || (dfReady && isPlayingRaw(rawBusy()));
  if(playing && !wasPlaying) resetSequence(now);
  wasPlaying=playing;

  if(playing){
    fadeTrail(now);
    uint8_t brightIndex=0, brightLevel=PULSE_MAX_BRIGHT;
    if(mode==ACCEL_PULSE){
      uint16_t period=pulsePeriodForStep(pulseStep);
      float t=(now-pulseStartMs)/(float)period;
      if(t>=1.0f){
        pulseStartMs+=period;
        if(++pulseStep>=PULSE_STEPS){ mode=RUN_DOWN; runIndex=1; nextRunStep=now+RUN_STEP_MS; }
        period=pulsePeriodForStep(pulseStep<PULSE_STEPS?pulseStep:(PULSE_STEPS-1));
        t=(now-pulseStartMs)/(float)period;
      }
      float wave=0.5f - 0.5f * cosf(2.0f * PI * t);
      brightIndex=0;
      brightLevel=PULSE_MIN_BRIGHT + (uint8_t)((PULSE_MAX_BRIGHT-PULSE_MIN_BRIGHT)*wave);
    }else{ // RUN_DOWN
      brightIndex=runIndex; brightLevel=PULSE_MAX_BRIGHT; trailLevel[brightIndex]=255;
      if(now>=nextRunStep){
        nextRunStep+=RUN_STEP_MS;
        if(++runIndex>=ACTIVE_LEDS) resetSequence(now);
      }
    }
    for(uint8_t i=0;i<ACTIVE_LEDS;i++){
      uint8_t level=BG_BRIGHTNESS;
      if(trailLevel[i]>level) level=trailLevel[i];
      if(i==brightIndex && brightLevel>level) level=brightLevel;
      strip.setPixelColor(i, scaledColor(GOLD_R,GOLD_G,GOLD_B,level));
    }
    for(uint8_t k=0;k<(NUM_LEDS-ACTIVE_LEDS);k++){
      uint8_t idx=ACTIVE_LEDS+k;
      if(!blue[k].blinkActive && now>=blue[k].nextBlinkAt){ blue[k].blinkActive=true; blue[k].blinkEndAt=now+randBetween(BLINK_MIN_MS,BLINK_MAX_MS); }
      if(blue[k].blinkActive && now>=blue[k].blinkEndAt){ blue[k].blinkActive=false; blue[k].nextBlinkAt=now+randBetween(BLINK_GAP_MIN_MS,BLINK_GAP_MAX_MS); }
      float tb=fmodf(((now % (uint32_t)BREATH_PERIOD_MS)/(float)BREATH_PERIOD_MS)+blue[k].phase,1.0f);
      float bwave=0.5f - 0.5f * cosf(2.0f * PI * tb);
      uint8_t breathLevel=BREATH_MIN + (uint8_t)((BREATH_MAX-BREATH_MIN)*bwave);
      uint8_t level= blue[k].blinkActive?BLINK_LEVEL : (breathLevel<BLUE_BG_FLOOR?BLUE_BG_FLOOR:breathLevel);
      strip.setPixelColor(idx, scaledColor(BLUE_R,BLUE_G,BLUE_B,level));
    }
  }else{
    for(uint8_t i=0;i<ACTIVE_LEDS;i++) strip.setPixelColor(i, scaledColor(GOLD_R,GOLD_G,GOLD_B,BG_BRIGHTNESS));
    for(uint8_t k=0;k<(NUM_LEDS-ACTIVE_LEDS);k++){ uint8_t idx=ACTIVE_LEDS+k; strip.setPixelColor(idx, scaledColor(BLUE_R,BLUE_G,BLUE_B,BLUE_BG_FLOOR)); }
  }
  strip.show(); delay(1);
}
