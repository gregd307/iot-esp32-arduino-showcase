#include <SoftwareSerial.h>
#include <Adafruit_NeoPixel.h>

/*** ---------------- USER SETTINGS ---------------- ***/
#define LED_PIN              6
#define NUM_PIXELS          5
#define MAX_BRIGHTNESS     200   // 0..255 safety cap

// Coin spin feel
#define COIN_RPM            30   // spins per minute PER COIN
#define PHASE_PER_PIXEL_DEG 12   // neighbors offset so they don't sync (0..360)
#define GLINT_SHARPNESS    3.0f  // higher = narrower specular flashes (2.0..5.0 good)
#define GAMMA              2.2f  // perceptual correction for brightness

// Gold shades (dim ↔ bright)
const uint8_t COIN_AMBIENT_R = 120, COIN_AMBIENT_G = 100, COIN_AMBIENT_B =  0;   // dim gold
const uint8_t COIN_PEAK_R    = 255, COIN_PEAK_G    = 255, COIN_PEAK_B    =  40;  // bright yellow-gold


// MP3 / YX5200
const uint8_t PIN_BUSY = 2;      // BUSY: LOW while playing (typical)
SoftwareSerial mp3(10, 11);      // D10=RX(from module TX), D11=TX(to module RX via divider)

// ---- MP3 helpers (keep these somewhere once) ----
void sendFrame(uint8_t cmd, uint16_t param=0) {
  uint8_t b[10]={0x7E,0xFF,0x06,cmd,0x00,(uint8_t)(param>>8),(uint8_t)(param&0xFF),0,0,0xEF};
  uint16_t s=0; for(int i=1;i<=6;i++) s+=b[i]; s=0-s; b[7]=s>>8; b[8]=s&0xFF;
  mp3.write(b,10); delay(120);
}
void resetModule()        { sendFrame(0x3F,0); }
void selectTF()           { sendFrame(0x09,0x0002); } // device = TF
void setVolume(uint8_t v) { sendFrame(0x06,v); }
void singleLoopOff()      { sendFrame(0x19,0x0000); } // disable repeat-one
void loopFolder(uint8_t f){ sendFrame(0x17,(uint16_t)f); } // LOOP FOLDER forever

/*** ---------------- MP3 CONTROL ---------------- ***/


static inline void playResume()         { sendFrame(0x0D,0); }
static inline void nextTrack()          { sendFrame(0x01,0); }



// Assume LOW=playing; code still works if yours is HIGH=playing—flip logic if needed.
inline bool isPlayingLevel(int level) { return level == LOW; }

/*** ---------------- LED STRIP ---------------- ***/
Adafruit_NeoPixel strip(NUM_PIXELS, LED_PIN, NEO_GRB + NEO_KHZ800);

// Linear blend between two colors (0..1)
static inline uint32_t lerpColor(uint8_t r1,uint8_t g1,uint8_t b1,
                                 uint8_t r2,uint8_t g2,uint8_t b2, float t) {
  if (t<0) t=0; if (t>1) t=1;
  uint8_t r = (uint8_t)(r1 + (r2 - r1)*t);
  uint8_t g = (uint8_t)(g1 + (g2 - g1)*t);
  uint8_t b = (uint8_t)(b1 + (b2 - b1)*t);
  return strip.Color(r,g,b);
}

// Simple gamma correction (approx) for 0..255
static inline uint8_t gamma8(uint8_t v) {
  float n = (float)v / 255.0f;
  n = powf(n, 1.0f / GAMMA);
  int out = (int)(n * 255.0f + 0.5f);
  if (out<0) out=0; if (out>255) out=255;
  return (uint8_t)out;
}

// Apply gamma to a Color32
uint32_t gammaColor(uint32_t c) {
  uint8_t r = (uint8_t)(c >> 16);
  uint8_t g = (uint8_t)(c >>  8);
  uint8_t b = (uint8_t)(c      );
  return strip.Color(gamma8(r), gamma8(g), gamma8(b));
}

/*** ---------------- COIN MODEL ---------------- ***/
/*
 Each pixel is its own coin:
 - We model brightness vs time with a double-sided specular: abs(sin(theta))^k
   (two flashes per rotation like edge highlights), added over a dim ambient.
 - theta_i(t) = omega*t + i*phase
*/
void renderCoins() {
  strip.setBrightness(MAX_BRIGHTNESS);

  // angular velocity: RPM -> rad/ms
  const float omega = (COIN_RPM / 60.0f) * (2.0f * PI) / 1000.0f; // rad per ms
  const float phasePerPixel = PHASE_PER_PIXEL_DEG * (PI/180.0f);

  const uint32_t now = millis();

  for (int i=0; i<NUM_PIXELS; ++i) {
    float theta = omega * now + phasePerPixel * i;

    // Base specular envelope: |sin(theta)| in [0..1], raised to sharpen glint
    float spec = fabsf(sinf(theta));
    spec = powf(spec, GLINT_SHARPNESS);  // sharper = thinner flashes

    // Mix ambient + specular (clamp 0..1)
    // Weight spec so it reaches bright gold at peaks, stays ambient otherwise
    float t = spec;  // 0..1
    uint32_t c = lerpColor(COIN_AMBIENT_R, COIN_AMBIENT_G, COIN_AMBIENT_B,
                           COIN_PEAK_R,    COIN_PEAK_G,    COIN_PEAK_B, t);

    // Optional subtle overall breathing to feel “alive” (slow 3 s cycle)
    float breath = (sinf((now % 3000) * (2.0f*PI/3000.0f)) + 1.0f) * 0.08f + 0.92f; // ~0.92..1.08
    // Scale color by breath (pre-gamma)
    uint8_t r = (uint8_t)(((c >> 16) & 0xFF) * breath);
    uint8_t g = (uint8_t)(((c >>  8) & 0xFF) * breath);
    uint8_t b = (uint8_t)(( c        & 0xFF) * breath);
    uint32_t cBreath = strip.Color(r,g,b);

    // Gamma for nicer gold at mid-levels
    strip.setPixelColor(i, gammaColor(cBreath));
  }

  strip.show();
}

/*** ---------------- SETUP / LOOP ---------------- ***/
void setup() {
  pinMode(PIN_BUSY, INPUT_PULLUP);
  strip.begin();
  strip.show();
  strip.setBrightness(MAX_BRIGHTNESS);

  Serial.begin(115200);
  delay(800);
  mp3.begin(9600);

  // MP3 init & start

  resetModule();   delay(1200);
  selectTF();      delay(600);
  singleLoopOff();
  setVolume(20);
  loopFolder(1);   // <-- plays /01/ 001,002,003... and repeats forever

  // ---- in loop() ----
  // no BUSY handling needed for playback; keep your LED animation loop as-is
}

void loop() {
  // 1) LED coins always animate
  renderCoins();

  // 2) Music loop (BUSY-driven): when a track ends, go to next
  static bool wasPlaying = false;
  int s = digitalRead(PIN_BUSY);
  bool playing = isPlayingLevel(s);

  if (playing) {
    wasPlaying = true;
  } else {
    static uint32_t idleSince = 0;
    if (wasPlaying) { idleSince = millis(); wasPlaying = false; }
    if (millis() - idleSince > 300) {
      singleLoopOff();
      nextTrack();
      // give it a moment to actually start
      uint32_t t0 = millis();
      while (millis() - t0 < 1500 && digitalRead(PIN_BUSY) != (int)LOW) { delay(10); }
    }
  }

  delay(4); // ~200 FPS render, cheap CPU time
}
