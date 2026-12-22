#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <Adafruit_NeoPixel.h>
#include <fauxmoESP.h>
#include <esp_heap_caps.h>

// =========================================================
// USER CONFIGURATION
// =========================================================
const char* WIFI_SSID     = "YOUR_WIFI_SSID";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
const char* HOSTNAME      = "ammobox";      // Web UI: http://ammobox.local:8080
const char* ALEXA_OUT1    = "Candy Canes";  // Alexa device name for Output 1

// 3 Independent Display Outputs (safe ESP32 GPIOs)
#define OUT1_PIN          16   // Output 1: Candy Canes
#define OUT2_PIN          17   // Output 2: Reserved for future display
#define OUT3_PIN          18   // Output 3: Reserved for future display

// Candy Cane Prop Settings (Output 1)
#define LEDS_PER_CANE     50   // Pixels per candy cane
#define ROW_WIDTH         3    // Pixels per horizontal row across a cane
#define MIN_CANES         1
#define MAX_CANES         12   // Adjust if you chain more than 12 canes
#define DEFAULT_CANES     2

#define DEFAULT_BRIGHTNESS 200
#define ANIMATION_DELAY    40  // Base frame interval in ms

// =========================================================
// OBJECTS & PERSISTENCE
// =========================================================
WebServer server(8080);   // Web UI on port 8080 (port 80 is used by Alexa/fauxmoESP)
fauxmoESP fauxmo;
Preferences prefs;

// Output 1 strip (length updated dynamically when numCanes changes)
Adafruit_NeoPixel strip1(DEFAULT_CANES * LEDS_PER_CANE, OUT1_PIN, NEO_GRB + NEO_KHZ800);

// Output 2 & 3 placeholders (ready to configure when you add those props)
// Adafruit_NeoPixel strip2(50, OUT2_PIN, NEO_GRB + NEO_KHZ800);
// Adafruit_NeoPixel strip3(50, OUT3_PIN, NEO_GRB + NEO_KHZ800);

// =========================================================
// CANDY CANE STATE (OUTPUT 1)
// =========================================================
const uint8_t NUM_SEQUENCES = 12;

const char* SEQUENCE_NAMES[NUM_SEQUENCES] = {
  "Candy Stripes",
  "Row Wipe",
  "Twinkle",
  "Theater Chase",
  "Breathing",
  "Candy Comet",
  "Alternating Canes",
  "Sparkle Snowfall",
  "Snow Streaks",
  "Holiday Swirl",
  "Gift Unwrap",
  "Cane Bursts"
};

bool     out1Power       = true;
bool     out1CycleAll    = true;    // true = cycle all 12 sequences, false = single sequence
uint8_t  out1Sequence    = 0;       // 0..11
uint8_t  out1NumCanes    = DEFAULT_CANES;
uint8_t  out1Brightness  = DEFAULT_BRIGHTNESS;

// Colors (initialized in setup)
uint32_t COLOR_RED;
uint32_t COLOR_GREEN;
uint32_t COLOR_WHITE;
uint32_t COLOR_OFF;

// Non-blocking animation state for Output 1
unsigned long animLastMs    = 0;
uint16_t      animStep      = 0;
uint8_t       animSub       = 0;
uint8_t       animPhase     = 0;
bool          animHold      = false;
unsigned long animHoldStart = 0;

// Pending Alexa command (applied safely in loop())
volatile bool    alexaPending      = false;
volatile bool    alexaPendingState = false;
volatile uint8_t alexaPendingValue = DEFAULT_BRIGHTNESS;

// Diagnostics
uint32_t bootFreeHeap        = 0;
uint32_t lowestLargestBlock  = UINT32_MAX;
uint32_t wifiReconnects      = 0;
uint32_t mdnsRestarts        = 0;
uint32_t alexaRestarts       = 0;
bool     wasWifiConnected    = false;
unsigned long lastWifiCheck  = 0;
unsigned long lastReconnect  = 0;

// =========================================================
// HELPERS (OUTPUT 1 - CANDY CANES)
// =========================================================
uint16_t totalLeds1() {
  return (uint16_t)out1NumCanes * LEDS_PER_CANE;
}

uint8_t rowsPerCane() {
  return (LEDS_PER_CANE + ROW_WIDTH - 1) / ROW_WIDTH;
}

uint16_t canePixelIndex(uint8_t cane, uint16_t pixelInCane) {
  return (uint16_t)cane * LEDS_PER_CANE + pixelInCane;
}

void setRowColor(uint8_t cane, uint8_t row, uint32_t color) {
  uint16_t basePixel = (uint16_t)row * ROW_WIDTH;
  for (uint8_t i = 0; i < ROW_WIDTH; i++) {
    uint16_t p = basePixel + i;
    if (p >= LEDS_PER_CANE) break;
    strip1.setPixelColor(canePixelIndex(cane, p), color);
  }
}

void fillCane(uint8_t cane, uint32_t color) {
  uint16_t start = (uint16_t)cane * LEDS_PER_CANE;
  for (uint16_t i = 0; i < LEDS_PER_CANE; i++) {
    strip1.setPixelColor(start + i, color);
  }
}

void clearStrip1() {
  strip1.clear();
}

void fadeStrip1(uint8_t num, uint8_t den) {
  uint16_t n = totalLeds1();
  for (uint16_t p = 0; p < n; p++) {
    uint32_t c = strip1.getPixelColor(p);
    uint8_t r = ((uint8_t)(c >> 16) * num) / den;
    uint8_t g = ((uint8_t)(c >> 8)  * num) / den;
    uint8_t b = ((uint8_t)(c)       * num) / den;
    strip1.setPixelColor(p, r, g, b);
  }
}

void resetAnimationState() {
  animStep      = 0;
  animSub       = 0;
  animPhase     = 0;
  animHold      = false;
  animHoldStart = 0;
  animLastMs    = 0;
  clearStrip1();
  if (!out1Power) {
    strip1.show();
  }
}

void advanceSequenceIfCycling() {
  if (out1CycleAll) {
    out1Sequence = (out1Sequence + 1) % NUM_SEQUENCES;
  }
  resetAnimationState();
}

void applyNumCanes(uint8_t newCount) {
  newCount = constrain(newCount, MIN_CANES, MAX_CANES);
  if (newCount == out1NumCanes) return;

  // Blank old pixels first so removed canes don't stay lit
  strip1.clear();
  strip1.show();

  out1NumCanes = newCount;
  strip1.updateLength(totalLeds1());
  strip1.setBrightness(out1Brightness);
  resetAnimationState();

  prefs.begin("ammobox", false);
  prefs.putUChar("o1_canes", out1NumCanes);
  prefs.end();
}

void saveOut1Prefs() {
  prefs.begin("ammobox", false);
  prefs.putBool("o1_power", out1Power);
  prefs.putBool("o1_cycle", out1CycleAll);
  prefs.putUChar("o1_seq", out1Sequence);
  prefs.putUChar("o1_canes", out1NumCanes);
  prefs.putUChar("o1_bright", out1Brightness);
  prefs.end();
}

void loadPrefs() {
  prefs.begin("ammobox", true);
  out1Power      = prefs.getBool("o1_power", true);
  out1CycleAll   = prefs.getBool("o1_cycle", true);
  out1Sequence   = prefs.getUChar("o1_seq", 0);
  out1NumCanes   = prefs.getUChar("o1_canes", DEFAULT_CANES);
  out1Brightness = prefs.getUChar("o1_bright", DEFAULT_BRIGHTNESS);
  prefs.end();

  if (out1Sequence >= NUM_SEQUENCES) out1Sequence = 0;
  out1NumCanes   = constrain(out1NumCanes, MIN_CANES, MAX_CANES);
  out1Brightness = constrain(out1Brightness, 20, 255);
}

// =========================================================
// NON-BLOCKING ANIMATION ENGINE (12 SEQUENCES)
// =========================================================
void updateCandyCanes() {
  if (!out1Power) return;

  unsigned long now = millis();
  uint16_t n = totalLeds1();
  uint8_t rows = rowsPerCane();

  switch (out1Sequence) {
    // 0: Classic Candy-Cane Stripes (60 steps)
    case 0: {
      if (now - animLastMs < ANIMATION_DELAY) return;
      animLastMs = now;
      for (uint8_t cane = 0; cane < out1NumCanes; cane++) {
        for (uint16_t p = 0; p < LEDS_PER_CANE; p++) {
          uint8_t stripe = (p + animStep) % 4;
          strip1.setPixelColor(canePixelIndex(cane, p), (stripe < 2) ? COLOR_RED : COLOR_WHITE);
        }
      }
      strip1.show();
      animStep++;
      if (animStep >= 60) advanceSequenceIfCycling();
      break;
    }

    // 1: Row Wipe Up Each Cane (R -> G -> W, 2 repeats)
    case 1: {
      if (now - animLastMs < ANIMATION_DELAY * 2) return;
      animLastMs = now;
      uint32_t stepColors[3] = { COLOR_RED, COLOR_GREEN, COLOR_WHITE };
      if (animStep == 0) clearStrip1();
      for (uint8_t cane = 0; cane < out1NumCanes; cane++) {
        for (uint8_t rr = 0; rr <= animStep; rr++) {
          setRowColor(cane, rr, stepColors[animSub]);
        }
      }
      strip1.show();
      animStep++;
      if (animStep >= rows) {
        animStep = 0;
        animSub++;
        if (animSub >= 3) {
          animSub = 0;
          animPhase++;
          if (animPhase >= 2) advanceSequenceIfCycling();
        }
      }
      break;
    }

    // 2: Twinkling Lights (120 steps)
    case 2: {
      if (now - animLastMs < ANIMATION_DELAY) return;
      animLastMs = now;
      fadeStrip1(3, 4);
      for (uint8_t j = 0; j < 5; j++) {
        uint16_t idx = random(n);
        uint8_t choice = random(3);
        uint32_t color = (choice == 0) ? COLOR_RED : (choice == 1) ? COLOR_GREEN : COLOR_WHITE;
        strip1.setPixelColor(idx, color);
      }
      strip1.show();
      animStep++;
      if (animStep >= 120) advanceSequenceIfCycling();
      break;
    }

    // 3: Theater Chase Stripes (3 offsets x 40 cycles)
    case 3: {
      if (now - animLastMs < ANIMATION_DELAY) return;
      animLastMs = now;
      for (uint16_t p = 0; p < n; p++) {
        if ((p + animSub + animStep) % 3 == 0) {
          uint8_t choice = (p / 3) % 3;
          uint32_t color = (choice == 0) ? COLOR_RED : (choice == 1) ? COLOR_GREEN : COLOR_WHITE;
          strip1.setPixelColor(p, color);
        } else {
          strip1.setPixelColor(p, COLOR_OFF);
        }
      }
      strip1.show();
      animStep++;
      if (animStep >= 40) {
        animStep = 0;
        animSub++;
        if (animSub >= 3) advanceSequenceIfCycling();
      }
      break;
    }

    // 4: Soft Breathing Glow (R -> G -> W, 2 cycles)
    case 4: {
      const uint16_t steps = 60;
      const uint16_t holdMs = 300;
      if (animHold) {
        if (now - animHoldStart < holdMs) return;
        animHold = false;
        animLastMs = now;
      }
      if (now - animLastMs < ANIMATION_DELAY) return;
      animLastMs = now;

      uint32_t colors[3] = { COLOR_RED, COLOR_GREEN, COLOR_WHITE };
      uint32_t col = colors[animSub];
      uint8_t cr = (uint8_t)(col >> 16);
      uint8_t cg = (uint8_t)(col >> 8);
      uint8_t cb = (uint8_t)(col);

      // animStep 0..60 = fade in, 61..121 = fade out
      uint16_t level = (animStep <= steps) ? animStep : (steps * 2 + 1 - animStep);
      uint8_t r = (cr * level) / steps;
      uint8_t g = (cg * level) / steps;
      uint8_t b = (cb * level) / steps;
      for (uint16_t p = 0; p < n; p++) {
        strip1.setPixelColor(p, r, g, b);
      }
      strip1.show();

      if (animStep == steps) {
        animHold = true;
        animHoldStart = now;
      }
      animStep++;
      if (animStep > steps * 2 + 1) {
        animStep = 0;
        animSub++;
        if (animSub >= 3) {
          animSub = 0;
          animPhase++;
          if (animPhase >= 2) advanceSequenceIfCycling();
        }
      }
      break;
    }

    // 5: Candy Cane Comet
    case 5: {
      if (now - animLastMs < ANIMATION_DELAY) return;
      animLastMs = now;
      const uint8_t tailLength = 10;
      clearStrip1();
      for (uint8_t t = 0; t < tailLength; t++) {
        int16_t pos = (int16_t)animStep - (int16_t)t;
        if (pos < 0) continue;
        uint16_t idx = (uint16_t)pos % n;
        uint8_t br = 255 - (t * (255 / tailLength));
        uint8_t r = br;
        uint8_t g = (br * t) / tailLength;
        strip1.setPixelColor(idx, strip1.Color(r, g, 0));
      }
      strip1.setPixelColor(animStep % n, COLOR_WHITE);
      strip1.show();
      animStep++;
      if (animStep >= n * 2) advanceSequenceIfCycling();
      break;
    }

    // 6: Alternating Cane Colors (6 cycles)
    case 6: {
      if (now - animLastMs < 700) return;
      animLastMs = now;
      uint32_t colors[3] = { COLOR_RED, COLOR_GREEN, COLOR_WHITE };
      for (uint8_t cane = 0; cane < out1NumCanes; cane++) {
        fillCane(cane, colors[(animStep + cane) % 3]);
      }
      strip1.show();
      animStep++;
      if (animStep >= 6) advanceSequenceIfCycling();
      break;
    }

    // 7: Sparkle Snowfall (120 steps)
    case 7: {
      if (now - animLastMs < ANIMATION_DELAY) return;
      animLastMs = now;
      fadeStrip1(7, 8);
      for (uint8_t cane = 0; cane < out1NumCanes; cane++) {
        setRowColor(cane, rows - 1, COLOR_GREEN);
        uint8_t topRow = random(0, min((uint8_t)4, rows));
        setRowColor(cane, topRow, COLOR_WHITE);
      }
      strip1.show();
      animStep++;
      if (animStep >= 120) advanceSequenceIfCycling();
      break;
    }

    // 8: Falling Snow Streaks (3 cycles)
    case 8: {
      if (now - animLastMs < ANIMATION_DELAY * 2) return;
      animLastMs = now;
      clearStrip1();
      for (uint8_t cane = 0; cane < out1NumCanes; cane++) {
        setRowColor(cane, animStep, COLOR_WHITE);
        if (animStep > 0) setRowColor(cane, animStep - 1, COLOR_GREEN);
      }
      strip1.show();
      animStep++;
      if (animStep >= rows) {
        animStep = 0;
        animSub++;
        if (animSub >= 3) advanceSequenceIfCycling();
      }
      break;
    }

    // 9: Holiday Swirl (80 steps)
    case 9: {
      if (now - animLastMs < ANIMATION_DELAY) return;
      animLastMs = now;
      for (uint8_t cane = 0; cane < out1NumCanes; cane++) {
        for (uint16_t p = 0; p < LEDS_PER_CANE; p++) {
          uint8_t phase = (p + cane * 5 + animStep) % 6;
          uint32_t col = (phase < 2) ? COLOR_RED : (phase < 4) ? COLOR_GREEN : COLOR_WHITE;
          strip1.setPixelColor(canePixelIndex(cane, p), col);
        }
      }
      strip1.show();
      animStep++;
      if (animStep >= 80) advanceSequenceIfCycling();
      break;
    }

    // 10: Gift Unwrap Wipe (Red hold -> wipe White -> hold -> wipe Green -> hold)
    case 10: {
      if (animHold) {
        if (now - animHoldStart < 400) return;
        animHold = false;
        animLastMs = now;
      }
      if (animSub == 0) {
        for (uint8_t cane = 0; cane < out1NumCanes; cane++) fillCane(cane, COLOR_RED);
        strip1.show();
        animSub = 1;
        animStep = 0;
        animHold = true;
        animHoldStart = now;
        return;
      }
      if (now - animLastMs < ANIMATION_DELAY * 2) return;
      animLastMs = now;

      uint32_t col = (animSub == 1) ? COLOR_WHITE : COLOR_GREEN;
      for (uint8_t cane = 0; cane < out1NumCanes; cane++) {
        setRowColor(cane, animStep, col);
      }
      strip1.show();
      animStep++;
      if (animStep >= rows) {
        animStep = 0;
        animSub++;
        animHold = true;
        animHoldStart = now;
        if (animSub >= 3) advanceSequenceIfCycling();
      }
      break;
    }

    // 11: Cane Bursts (20 bursts)
    case 11: {
      uint16_t interval = (animSub == 0) ? 200 : 80;
      if (now - animLastMs < interval) return;
      animLastMs = now;

      if (animSub == 0) {
        uint8_t cane = random(out1NumCanes);
        uint8_t choice = animStep % 3;
        uint32_t col = (choice == 0) ? COLOR_RED : (choice == 1) ? COLOR_GREEN : COLOR_WHITE;
        fillCane(cane, col);
        strip1.show();
        animSub = 1;
      } else {
        fadeStrip1(2, 3);
        strip1.show();
        animSub = 0;
        animStep++;
        if (animStep >= 20) advanceSequenceIfCycling();
      }
      break;
    }
  }
}

// =========================================================
// DIAGNOSTICS & WIFI RECOVERY
// =========================================================
String formatUptime() {
  unsigned long sec = millis() / 1000;
  unsigned long days = sec / 86400; sec %= 86400;
  unsigned long hrs  = sec / 3600;  sec %= 3600;
  unsigned long mins = sec / 60;    sec %= 60;
  char buf[32];
  snprintf(buf, sizeof(buf), "%lud %02lu:%02lu:%02lu", days, hrs, mins, sec);
  return String(buf);
}

void updateHeapStats() {
  uint32_t largest = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
  if (largest < lowestLargestBlock) lowestLargestBlock = largest;
}

void checkWiFiConnection() {
  unsigned long now = millis();
  if (now - lastWifiCheck < 10000) return;
  lastWifiCheck = now;

  bool connected = (WiFi.status() == WL_CONNECTED);
  if (connected && !wasWifiConnected) {
    wasWifiConnected = true;
    MDNS.end();
    if (MDNS.begin(HOSTNAME)) {
      MDNS.addService("http", "tcp", 8080);
      mdnsRestarts++;
    }
    server.begin();
    fauxmo.enable(false);
    fauxmo.enable(true);
    alexaRestarts++;
  } else if (!connected) {
    wasWifiConnected = false;
    if (now - lastReconnect >= 5000) {
      lastReconnect = now;
      wifiReconnects++;
      WiFi.reconnect();
    }
  }
}

void setupAlexa() {
  fauxmo.createServer(true);
  fauxmo.setPort(80);
  fauxmo.enable(true);

  fauxmo.addDevice(ALEXA_OUT1);
  // Future outputs can be added here:
  // fauxmo.addDevice("Output Two");
  // fauxmo.addDevice("Output Three");

  fauxmo.onSetState([](unsigned char device_id, const char* device_name, bool state, unsigned char value) {
    if (strcmp(device_name, ALEXA_OUT1) == 0) {
      alexaPendingState = state;
      alexaPendingValue = value;
      alexaPending = true;
    }
  });
}

void processAlexaCommands() {
  if (!alexaPending) return;
  alexaPending = false;

  bool state = alexaPendingState;
  uint8_t value = alexaPendingValue;

  if (state) {
    out1Power = true;
    if (value >= 20) {
      out1Brightness = value;
      strip1.setBrightness(out1Brightness);
    }
    resetAnimationState();
  } else {
    out1Power = false;
    strip1.clear();
    strip1.show();
  }
  saveOut1Prefs();
}

// =========================================================
// WEB INTERFACE (Matches Landscape Lanterns Dark-Glass UI)
// =========================================================
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1, maximum-scale=1, user-scalable=no, viewport-fit=cover">
<meta name="apple-mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-status-bar-style" content="black-translucent">
<meta name="apple-mobile-web-app-title" content="Ammo Box">
<meta name="theme-color" content="#081019">
<title>Ammo Box Controller</title>
<style>
* { box-sizing:border-box; -webkit-tap-highlight-color:transparent; }
html { background:#081019; }
body {
  margin:0;
  min-height:100vh;
  background: radial-gradient(circle at top, #183149 0%, #0c1824 38%, #081019 100%);
  color:white;
  font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Arial, sans-serif;
  padding-top: max(12px, env(safe-area-inset-top));
  padding-left:14px;
  padding-right:14px;
  padding-bottom: max(25px, env(safe-area-inset-bottom));
}
.app { max-width:520px; margin:auto; }
.header { text-align:center; padding: 10px 0 14px; }
.appIcon { font-size:46px; filter: drop-shadow(0 0 14px rgba(255,90,90,.45)); }
h1 { margin: 3px 0 2px; font-size:27px; color:#ffd166; }
.subtitle { color:#8194a8; font-size:13px; }

/* OUTPUT TABS */
.tabs { display:grid; grid-template-columns: 1fr 1fr 1fr; gap:8px; margin-bottom:14px; }
.tabBtn {
  background: rgba(25, 38, 52, .9);
  color:#8fa3b7;
  border: 1px solid rgba(255,255,255,.08);
  border-radius:14px;
  padding:11px 6px;
  font-size:13px;
  font-weight:750;
  cursor:pointer;
}
.tabBtn.active {
  background:#1f3b57;
  color:#ffd166;
  outline: 2px solid #ffd166;
}
.tabPanel { display:none; }
.tabPanel.active { display:block; }

/* CARDS */
.card {
  background: rgba(25, 38, 52, .94);
  border: 1px solid rgba(255, 255, 255, .06);
  border-radius:22px;
  padding:18px;
  margin-bottom:15px;
  box-shadow: 0 12px 30px rgba(0,0,0,.28);
}
.statusTop {
  display:flex;
  justify-content: space-between;
  align-items:center;
  font-size:13px;
  font-weight:700;
}
.online { color:#4ade80; }
.offline { color:#ff6464; }
.powerTextOn { color:#4ade80; }
.powerTextOff { color:#ff8585; }
.current { text-align:center; padding: 18px 0 18px; }
.seqIcon { font-size:38px; margin-bottom:5px; }
.seqName { font-size:26px; font-weight:800; letter-spacing: -.5px; }
.mode { color:#a8b7c6; margin-top:6px; font-size:14px; }

/* BUTTONS */
button {
  width:100%;
  border:0;
  border-radius:15px;
  padding: 15px 7px;
  font-size:15px;
  font-weight:750;
  cursor:pointer;
  transition: transform .08s, opacity .08s, box-shadow .15s, outline .15s;
  touch-action: manipulation;
}
button:active { transform: scale(.96); opacity:.83; }

.power { display:grid; grid-template-columns: 1fr 1fr; gap:11px; }
.powerOn { background:#1e8f49; color:white; }
.powerOff { background:#a93636; color:white; }
.powerOn.active {
  background:#26d366;
  box-shadow: 0 0 22px rgba(38,211,102,.55);
  outline: 3px solid rgba(255,255,255,.9);
}
.powerOff.active {
  background:#ef4444;
  box-shadow: 0 0 22px rgba(239,68,68,.5);
  outline: 3px solid rgba(255,255,255,.9);
}

/* CANE COUNTER */
.caneRow {
  display:flex;
  align-items:center;
  justify-content:space-between;
  gap:12px;
}
.caneBtn {
  width:56px;
  height:52px;
  font-size:24px;
  background:#243b55;
  color:white;
  padding:0;
}
.caneDisplay { text-align:center; flex:1; }
.caneCount { font-size:24px; font-weight:800; color:#ffd166; }
.caneLeds { font-size:12px; color:#8fa3b7; margin-top:2px; }

/* ALL SEQUENCES */
.auto { background:#145cb8; color:white; margin-bottom:13px; }
.auto.active {
  background:#2384ff;
  outline: 3px solid white;
  box-shadow: 0 0 24px rgba(35,132,255,.55);
}

/* SEQUENCE GRID */
.sectionTitle {
  color:#8fa3b7;
  font-size:12px;
  letter-spacing:1.4px;
  font-weight:800;
  text-align:center;
  margin: 2px 0 13px;
}
.grid { display:grid; grid-template-columns: 1fr 1fr; gap:10px; }
.seqButton {
  position:relative;
  min-height:56px;
  outline: 0 solid transparent;
  color:white;
}
.seqButton.active {
  outline: 3px solid white;
  box-shadow: 0 0 23px rgba(255,255,255,.32);
  transform: scale(1.015);
}
.seqButton.active::after {
  content:"✓";
  position:absolute;
  right:8px;
  top:6px;
  width:21px;
  height:21px;
  border-radius:50%;
  display:flex;
  align-items:center;
  justify-content:center;
  background: rgba(0,0,0,.42);
  color:white;
  font-size:13px;
}
.cRed    { background: linear-gradient(135deg, #d83232, #9e1b1b); }
.cGreen  { background: linear-gradient(135deg, #1d964b, #0f6330); }
.cFest   { background: linear-gradient(135deg, #d83232, #24964b); }
.cSnow   { background: linear-gradient(135deg, #4fa8d6, #28648a); }

/* BRIGHTNESS */
.brightnessHeader {
  display:flex;
  justify-content: space-between;
  align-items:center;
  margin-bottom:15px;
}
.brightnessTitle { font-weight:800; font-size:17px; }
#brightnessValue { color:#ffd166; font-size:19px; font-weight:800; }
input[type=range] {
  -webkit-appearance:none;
  appearance:none;
  width:100%;
  height:35px;
  background:transparent;
}
input[type=range]::-webkit-slider-runnable-track {
  height:8px;
  border-radius:8px;
  background: linear-gradient(90deg, #41566c, #ffd166);
}
input[type=range]::-webkit-slider-thumb {
  -webkit-appearance:none;
  width:28px;
  height:28px;
  border-radius:50%;
  background:white;
  margin-top:-10px;
  box-shadow: 0 2px 10px rgba(0,0,0,.5);
}
.placeholder { text-align:center; color:#8fa3b7; padding:24px 10px; }
.footer { text-align:center; color:#607286; font-size:11px; padding: 5px 0 15px; }
</style>
</head>
<body>
<div class="app">
  <div class="header">
    <div class="appIcon">🍬</div>
    <h1>Ammo Box Controller</h1>
    <div class="subtitle">ESP32 3-Output Holiday Display</div>
  </div>

  <!-- 3 OUTPUT TABS -->
  <div class="tabs">
    <button id="tab1" class="tabBtn active" onclick="showTab(1)">🍬 Out 1<br>Canes</button>
    <button id="tab2" class="tabBtn" onclick="showTab(2)">✨ Out 2<br>Future</button>
    <button id="tab3" class="tabBtn" onclick="showTab(3)">🎄 Out 3<br>Future</button>
  </div>

  <!-- OUTPUT 1: CANDY CANES -->
  <div id="panel1" class="tabPanel active">
    <div class="card">
      <div class="statusTop">
        <span id="connection" class="online">● ONLINE</span>
        <span id="powerStatus" class="powerTextOff">LIGHTS OFF</span>
      </div>
      <div class="current">
        <div id="seqIcon" class="seqIcon">🍬</div>
        <div id="seqName" class="seqName">Loading...</div>
        <div id="modeText" class="mode"></div>
      </div>
      <div class="power">
        <button id="onButton" class="powerOn" onclick="setPower('on')">ON</button>
        <button id="offButton" class="powerOff" onclick="setPower('off')">OFF</button>
      </div>
    </div>

    <!-- CANDY CANE COUNT -->
    <div class="card">
      <div class="sectionTitle">CANDY CANE COUNT</div>
      <div class="caneRow">
        <button class="caneBtn" onclick="changeCanes(-1)">−</button>
        <div class="caneDisplay">
          <div id="caneCount" class="caneCount">-- Canes</div>
          <div id="caneLeds" class="caneLeds">-- LEDs (50 / cane)</div>
        </div>
        <button class="caneBtn" onclick="changeCanes(1)">+</button>
      </div>
    </div>

    <!-- SEQUENCES -->
    <div class="card">
      <div class="sectionTitle">PLAYBACK MODE</div>
      <button id="allButton" class="auto" onclick="setAll()">🔄 ALL SEQUENCES (CYCLE)</button>
      <div class="sectionTitle">SELECT SINGLE SEQUENCE</div>
      <div class="grid">
        <button id="seq0"  class="seqButton cRed"   onclick="setSeq(0)">🍬 Candy Stripes</button>
        <button id="seq1"  class="seqButton cGreen" onclick="setSeq(1)">⬆️ Row Wipe</button>
        <button id="seq2"  class="seqButton cFest"  onclick="setSeq(2)">✨ Twinkle</button>
        <button id="seq3"  class="seqButton cRed"   onclick="setSeq(3)">🎬 Theater Chase</button>
        <button id="seq4"  class="seqButton cGreen" onclick="setSeq(4)">🌬️ Breathing</button>
        <button id="seq5"  class="seqButton cFest"  onclick="setSeq(5)">☄️ Candy Comet</button>
        <button id="seq6"  class="seqButton cRed"   onclick="setSeq(6)">🔁 Alt Canes</button>
        <button id="seq7"  class="seqButton cSnow"  onclick="setSeq(7)">❄️ Snowfall</button>
        <button id="seq8"  class="seqButton cSnow"  onclick="setSeq(8)">🌨️ Snow Streaks</button>
        <button id="seq9"  class="seqButton cFest"  onclick="setSeq(9)">🌀 Holiday Swirl</button>
        <button id="seq10" class="seqButton cGreen" onclick="setSeq(10)">🎁 Gift Unwrap</button>
        <button id="seq11" class="seqButton cRed"   onclick="setSeq(11)">💥 Cane Bursts</button>
      </div>
    </div>

    <!-- BRIGHTNESS -->
    <div class="card">
      <div class="brightnessHeader">
        <div class="brightnessTitle">☀️ Brightness</div>
        <div id="brightnessValue">--</div>
      </div>
      <input id="brightness" type="range" min="20" max="255" value="200">
    </div>
  </div>

  <!-- OUTPUT 2 PLACEHOLDER -->
  <div id="panel2" class="tabPanel">
    <div class="card placeholder">
      <h2>✨ Output 2 (GPIO 17)</h2>
      <p>Ready for your second display prop.</p>
    </div>
  </div>

  <!-- OUTPUT 3 PLACEHOLDER -->
  <div id="panel3" class="tabPanel">
    <div class="card placeholder">
      <h2>🎄 Output 3 (GPIO 18)</h2>
      <p>Ready for your third display prop.</p>
    </div>
  </div>

  <!-- SYSTEM HEALTH -->
  <div class="card">
    <div class="sectionTitle">SYSTEM HEALTH</div>
    <div id="diagText" style="font-size:13px; line-height:1.6; color:#b8c7d9;">Loading diagnostics...</div>
  </div>

  <div class="footer">🍬 ammobox.local:8080</div>
</div>

<script>
let brightnessTimer;
let userMovingSlider = false;
let currentCanes = 2;

const seqIcons = ['🍬','⬆️','✨','🎬','🌬️','☄️','🔁','❄️','🌨️','🌀','🎁','💥'];

function showTab(n) {
  for (let i = 1; i <= 3; i++) {
    document.getElementById('tab' + i).classList.toggle('active', i === n);
    document.getElementById('panel' + i).classList.toggle('active', i === n);
  }
}

function updateScreen(d) {
  const conn = document.getElementById('connection');
  conn.className = 'online';
  conn.innerText = '● ONLINE';

  const pStat = document.getElementById('powerStatus');
  const onBtn = document.getElementById('onButton');
  const offBtn = document.getElementById('offButton');
  if (d.power) {
    pStat.innerText = 'LIGHTS ON';
    pStat.className = 'powerTextOn';
    onBtn.classList.add('active');
    offBtn.classList.remove('active');
  } else {
    pStat.innerText = 'LIGHTS OFF';
    pStat.className = 'powerTextOff';
    offBtn.classList.add('active');
    onBtn.classList.remove('active');
  }

  document.getElementById('seqName').innerText = d.sequenceName;
  document.getElementById('seqIcon').innerText = seqIcons[d.sequence] || '🍬';
  document.getElementById('modeText').innerText = d.cycleAll ? '🔄 Cycling All 12 Sequences' : '🎛️ Single Sequence Mode';

  currentCanes = d.numCanes;
  document.getElementById('caneCount').innerText = d.numCanes + (d.numCanes === 1 ? ' Cane' : ' Canes');
  document.getElementById('caneLeds').innerText = (d.numCanes * 50) + ' LEDs (50 / cane)';

  document.getElementById('allButton').classList.toggle('active', d.cycleAll);
  for (let i = 0; i < 12; i++) {
    document.getElementById('seq' + i).classList.toggle('active', !d.cycleAll && d.sequence === i);
  }

  const slider = document.getElementById('brightness');
  if (!userMovingSlider) {
    slider.value = d.brightness;
    showBrightness(d.brightness);
  }
}

async function loadStatus() {
  try {
    const r = await fetch('/api/out1/status', { cache:'no-store' });
    if (!r.ok) throw new Error();
    updateScreen(await r.json());
  } catch(e) {
    const conn = document.getElementById('connection');
    conn.className = 'offline';
    conn.innerText = '● OFFLINE';
  }
}

async function setPower(state) {
  try {
    await fetch('/api/out1/power?state=' + encodeURIComponent(state));
    setTimeout(loadStatus, 80);
  } catch(e) { loadStatus(); }
}

async function setAll() {
  try {
    await fetch('/api/out1/all');
    setTimeout(loadStatus, 80);
  } catch(e) { loadStatus(); }
}

async function setSeq(id) {
  try {
    await fetch('/api/out1/sequence?id=' + id);
    setTimeout(loadStatus, 80);
  } catch(e) { loadStatus(); }
}

async function changeCanes(delta) {
  const next = Math.max(1, Math.min(12, currentCanes + delta));
  if (next === currentCanes) return;
  try {
    await fetch('/api/out1/canes?count=' + next);
    setTimeout(loadStatus, 80);
  } catch(e) { loadStatus(); }
}

function showBrightness(v) {
  document.getElementById('brightnessValue').innerText = Math.round(v / 255 * 100) + '%';
}

const slider = document.getElementById('brightness');
slider.addEventListener('touchstart', () => userMovingSlider = true);
slider.addEventListener('mousedown',  () => userMovingSlider = true);
slider.addEventListener('input', function() {
  userMovingSlider = true;
  showBrightness(this.value);
  clearTimeout(brightnessTimer);
  brightnessTimer = setTimeout(async () => {
    try { await fetch('/api/out1/brightness?value=' + this.value); } catch(e) {}
  }, 100);
});
slider.addEventListener('touchend', () => { userMovingSlider = false; setTimeout(loadStatus, 200); });
slider.addEventListener('mouseup',  () => { userMovingSlider = false; setTimeout(loadStatus, 200); });

async function refreshDiagnostics() {
  try {
    const r = await fetch('/api/diagnostics', { cache:'no-store' });
    const d = await r.json();
    document.getElementById('diagText').innerHTML =
      'Uptime: <b>' + d.uptime + '</b><br>' +
      'Free heap: <b>' + d.freeHeap.toLocaleString() + ' bytes</b> (Min: ' + d.minFreeHeap.toLocaleString() + ')<br>' +
      'Largest block: <b>' + d.largestBlock.toLocaleString() + ' bytes</b><br>' +
      'WiFi reconnects: <b>' + d.wifiReconnects + '</b> | mDNS: <b>' + d.mdnsRestarts + '</b> | Alexa: <b>' + d.alexaRestarts + '</b><br>' +
      'RSSI: <b>' + d.rssi + ' dBm</b> | IP: <b>' + d.ip + '</b><br>' +
      'MAC: <b>' + d.mac + '</b>';
  } catch(e) {
    document.getElementById('diagText').textContent = 'Diagnostics unavailable';
  }
}

loadStatus();
setInterval(loadStatus, 3000);
refreshDiagnostics();
setInterval(refreshDiagnostics, 30000);
</script>
</body>
</html>
)rawliteral";

// =========================================================
// HTTP ROUTE HANDLERS
// =========================================================
void setupWebServer() {
  server.on("/", HTTP_GET, []() {
    server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
  });

  server.on("/api/out1/status", HTTP_GET, []() {
    String json = "{";
    json += "\"online\":true,";
    json += "\"power\":";        json += out1Power ? "true," : "false,";
    json += "\"cycleAll\":";     json += out1CycleAll ? "true," : "false,";
    json += "\"sequence\":";     json += String(out1Sequence) + ",";
    json += "\"sequenceName\":\""; json += SEQUENCE_NAMES[out1Sequence]; json += "\",";
    json += "\"numCanes\":";     json += String(out1NumCanes) + ",";
    json += "\"brightness\":";   json += String(out1Brightness);
    json += "}";
    server.send(200, "application/json; charset=utf-8", json);
  });

  server.on("/api/out1/power", HTTP_GET, []() {
    if (!server.hasArg("state")) { server.send(400, "text/plain", "Missing state"); return; }
    String st = server.arg("state");
    if (st == "on") {
      out1Power = true;
      resetAnimationState();
    } else if (st == "off") {
      out1Power = false;
      strip1.clear();
      strip1.show();
    } else {
      server.send(400, "text/plain", "Invalid state");
      return;
    }
    saveOut1Prefs();
    server.send(200, "text/plain", "OK");
  });

  server.on("/api/out1/all", HTTP_GET, []() {
    out1CycleAll = true;
    saveOut1Prefs();
    server.send(200, "text/plain", "OK");
  });

  server.on("/api/out1/sequence", HTTP_GET, []() {
    if (!server.hasArg("id")) { server.send(400, "text/plain", "Missing id"); return; }
    int id = server.arg("id").toInt();
    if (id < 0 || id >= NUM_SEQUENCES) { server.send(400, "text/plain", "Invalid id"); return; }
    out1CycleAll = false;
    out1Sequence = (uint8_t)id;
    resetAnimationState();
    saveOut1Prefs();
    server.send(200, "text/plain", "OK");
  });

  server.on("/api/out1/canes", HTTP_GET, []() {
    if (!server.hasArg("count")) { server.send(400, "text/plain", "Missing count"); return; }
    int c = server.arg("count").toInt();
    applyNumCanes((uint8_t)constrain(c, MIN_CANES, MAX_CANES));
    server.send(200, "text/plain", "OK");
  });

  server.on("/api/out1/brightness", HTTP_GET, []() {
    if (!server.hasArg("value")) { server.send(400, "text/plain", "Missing value"); return; }
    out1Brightness = (uint8_t)constrain(server.arg("value").toInt(), 20, 255);
    strip1.setBrightness(out1Brightness);
    strip1.show();
    saveOut1Prefs();
    server.send(200, "text/plain", "OK");
  });

  server.on("/api/diagnostics", HTTP_GET, []() {
    updateHeapStats();
    String json = "{";
    json += "\"uptime\":\"" + formatUptime() + "\",";
    json += "\"bootFreeHeap\":" + String(bootFreeHeap) + ",";
    json += "\"freeHeap\":" + String(ESP.getFreeHeap()) + ",";
    json += "\"minFreeHeap\":" + String(ESP.getMinFreeHeap()) + ",";
    json += "\"largestBlock\":" + String(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)) + ",";
    json += "\"lowestLargestBlock\":" + String(lowestLargestBlock) + ",";
    json += "\"wifiReconnects\":" + String(wifiReconnects) + ",";
    json += "\"mdnsRestarts\":" + String(mdnsRestarts) + ",";
    json += "\"alexaRestarts\":" + String(alexaRestarts) + ",";
    json += "\"rssi\":" + String(WiFi.RSSI()) + ",";
    json += "\"ip\":\"" + WiFi.localIP().toString() + "\",";
    json += "\"mac\":\"" + WiFi.macAddress() + "\"";
    json += "}";
    server.send(200, "application/json; charset=utf-8", json);
  });

  server.begin();
}

// =========================================================
// SETUP & LOOP
// =========================================================
void setup() {
  Serial.begin(115200);
  delay(200);

  bootFreeHeap = ESP.getFreeHeap();
  loadPrefs();

  // Initialize Output 1 (Candy Canes)
  strip1.updateLength(totalLeds1());
  strip1.begin();
  strip1.setBrightness(out1Brightness);
  strip1.clear();
  strip1.show();

  COLOR_RED   = strip1.Color(255, 0,   0);
  COLOR_GREEN = strip1.Color(0,   255, 0);
  COLOR_WHITE = strip1.Color(255, 255, 255);
  COLOR_OFF   = strip1.Color(0,   0,   0);

  randomSeed(esp_random());

  // Connect to Wi-Fi
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to WiFi");
  unsigned long startAttempt = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 15000) {
    delay(250);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    wasWifiConnected = true;
    Serial.print("Connected! IP: ");
    Serial.println(WiFi.localIP());
    if (MDNS.begin(HOSTNAME)) {
      MDNS.addService("http", "tcp", 8080);
      Serial.printf("Web UI: http://%s.local:8080\n", HOSTNAME);
    }
  } else {
    Serial.println("WiFi not connected yet — running lights offline and retrying in background.");
  }

  setupAlexa();
  setupWebServer();
  updateHeapStats();
}

void loop() {
  checkWiFiConnection();
  if (WiFi.status() == WL_CONNECTED) {
    fauxmo.handle();
    server.handleClient();
  }

  processAlexaCommands();

  // Output 1: Candy Canes
  updateCandyCanes();

  // Output 2 & 3 update calls will go right here later
}
