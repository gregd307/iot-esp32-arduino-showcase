#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <Adafruit_NeoPixel.h>
#include <fauxmoESP.h>

// ====================================================
// WIFI
// ====================================================

#define WIFI_SSID     "YOUR_WIFI_SSID"
#define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"

#define HOSTNAME "lanterns"

// ====================================================
// LED SETUP
// ====================================================

#define LED_PIN   5
#define LED_COUNT 8

Adafruit_NeoPixel lanterns(
  LED_COUNT,
  LED_PIN,
  NEO_RGB + NEO_KHZ800
);

// ====================================================
// ALEXA
// ====================================================

fauxmoESP fauxmo;

#define ALEXA_DEVICE "Landscape Lanterns"

// ====================================================
// WEB SERVER / STORAGE
// ====================================================

WebServer server(8080);
Preferences preferences;

// ====================================================
// THEMES
// ====================================================

enum Theme {
  THEME_FIRE = 0,
  THEME_HALLOWEEN,
  THEME_CHRISTMAS,
  THEME_STPATRICKS,
  THEME_VALENTINE,
  THEME_EASTER,
  THEME_JULY4,
  THEME_THANKSGIVING
};

Theme currentTheme = THEME_FIRE;

// ====================================================
// LANTERN STATE
// ====================================================

enum LanternState {
  STATE_OFF,
  STATE_IGNITING,
  STATE_RUNNING,
  STATE_FADING
};

LanternState lanternState = STATE_OFF;

int currentBrightness[LED_COUNT];
int targetBrightness[LED_COUNT];

float flameWarmth[LED_COUNT];

int masterBrightness = 200;

unsigned long lastEffectUpdate = 0;
unsigned long stateStartTime = 0;
unsigned long lastPatternChange = 0;

const unsigned long EFFECT_UPDATE_MS = 40;
const unsigned long IGNITION_TIME = 1600;
const unsigned long FADE_TIME = 1800;

// ====================================================
// COLOR HELPER
// ====================================================

uint32_t makeColor(
  int r,
  int g,
  int b,
  float scale = 1.0
) {

  float brightnessScale =
    (masterBrightness / 255.0) * scale;

  r = constrain(
    (int)(r * brightnessScale),
    0,
    255
  );

  g = constrain(
    (int)(g * brightnessScale),
    0,
    255
  );

  b = constrain(
    (int)(b * brightnessScale),
    0,
    255
  );

  return lanterns.Color(r, g, b);
}

// ====================================================
// THEME NAME
// ====================================================

String themeName() {

  switch (currentTheme) {

    case THEME_FIRE:
      return "Classic Fire";

    case THEME_HALLOWEEN:
      return "Halloween";

    case THEME_CHRISTMAS:
      return "Christmas";

    case THEME_STPATRICKS:
      return "St. Patrick's Day";

    case THEME_VALENTINE:
      return "Valentine's Day";

    case THEME_EASTER:
      return "Easter";

    case THEME_JULY4:
      return "Fourth of July";

    case THEME_THANKSGIVING:
      return "Thanksgiving";
  }

  return "Unknown";
}

// ====================================================
// SAVE SETTINGS
// ====================================================

void saveSettings() {

  preferences.putInt(
    "theme",
    (int)currentTheme
  );

  preferences.putInt(
    "brightness",
    masterBrightness
  );
}

// ====================================================
// LOAD SETTINGS
// ====================================================

void loadSettings() {

  int savedTheme =
    preferences.getInt(
      "theme",
      THEME_FIRE
    );

  if (
    savedTheme < THEME_FIRE ||
    savedTheme > THEME_THANKSGIVING
  ) {
    savedTheme = THEME_FIRE;
  }

  currentTheme =
    (Theme)savedTheme;

  masterBrightness =
    preferences.getInt(
      "brightness",
      200
    );

  masterBrightness =
    constrain(
      masterBrightness,
      20,
      255
    );
}

// ====================================================
// WIFI
// ====================================================

void connectWiFi() {

  WiFi.mode(WIFI_STA);

  WiFi.setHostname(HOSTNAME);

  WiFi.begin(
    WIFI_SSID,
    WIFI_PASSWORD
  );

  Serial.print(
    "Connecting to WiFi"
  );

  while (
    WiFi.status() != WL_CONNECTED
  ) {

    delay(500);
    Serial.print(".");
  }

  Serial.println();

  Serial.println(
    "WiFi connected!"
  );

  Serial.print(
    "IP address: "
  );

  Serial.println(
    WiFi.localIP()
  );

  if (MDNS.begin(HOSTNAME)) {

    MDNS.addService(
      "http",
      "tcp",
      8080
    );

    Serial.println(
      "mDNS started."
    );

    Serial.println(
      "Open: http://lanterns.local"
    );

  } else {

    Serial.println(
      "mDNS failed."
    );
  }
}

// ====================================================
// FIRE INITIALIZATION
// ====================================================

void initializeFire() {

  for (
    int i = 0;
    i < LED_COUNT;
    i++
  ) {

    currentBrightness[i] =
      random(80, 170);

    targetBrightness[i] =
      random(110, 220);

    flameWarmth[i] =
      random(25, 48) / 100.0;
  }
}

// ====================================================
// FIRE COLOR
// ====================================================

uint32_t fireColor(
  int brightness,
  float warmth,
  float scale = 1.0
) {

  brightness =
    constrain(
      brightness,
      0,
      255
    );

  int r = brightness;

  int g =
    brightness * warmth;

  int b =
    brightness * 0.008;

  return makeColor(
    r,
    g,
    b,
    scale
  );
}

// ====================================================
// CLASSIC FIRE
// ====================================================

void updateFire() {

  for (
    int i = 0;
    i < LED_COUNT;
    i++
  ) {

    if (random(100) < 14) {

      targetBrightness[i] =
        random(105, 215);

      int event =
        random(100);

      if (event < 7) {

        targetBrightness[i] =
          random(220, 256);

        flameWarmth[i] =
          random(44, 58) / 100.0;

      }

      else if (event < 17) {

        targetBrightness[i] =
          random(55, 105);

        flameWarmth[i] =
          random(20, 30) / 100.0;

      }

      else {

        flameWarmth[i] =
          random(27, 43) / 100.0;
      }
    }

    if (
      currentBrightness[i] <
      targetBrightness[i]
    ) {

      currentBrightness[i] +=
        random(1, 5);
    }

    else if (
      currentBrightness[i] >
      targetBrightness[i]
    ) {

      currentBrightness[i] -=
        random(1, 4);
    }

    currentBrightness[i] =
      constrain(
        currentBrightness[i],
        40,
        255
      );

    lanterns.setPixelColor(
      i,
      fireColor(
        currentBrightness[i],
        flameWarmth[i]
      )
    );
  }

  lanterns.show();
}

// ====================================================
// HALLOWEEN
// ====================================================

void updateHalloween() {

  for (
    int i = 0;
    i < LED_COUNT;
    i++
  ) {

    float flicker =
      random(75, 101) / 100.0;

    if (i % 2 == 0) {

      // Orange
      lanterns.setPixelColor(
        i,
        makeColor(
          255,
          45,
          0,
          flicker
        )
      );

    } else {

      // Purple
      lanterns.setPixelColor(
        i,
        makeColor(
          145,
          0,
          255,
          flicker
        )
      );
    }
  }

  // Occasional eerie dark blink
  if (random(100) < 3) {

    int pixel =
      random(LED_COUNT);

    lanterns.setPixelColor(
      pixel,
      makeColor(
        20,
        0,
        10
      )
    );
  }

  lanterns.show();
}

// ====================================================
// CHRISTMAS
// ====================================================

void updateChristmas() {

  static bool swapColors = false;

  if (
    millis() - lastPatternChange >
    1200
  ) {

    lastPatternChange =
      millis();

    swapColors =
      !swapColors;
  }

  for (
    int i = 0;
    i < LED_COUNT;
    i++
  ) {

    bool red =
      ((i % 2) == 0);

    if (swapColors) {
      red = !red;
    }

    if (red) {

      lanterns.setPixelColor(
        i,
        makeColor(
          255,
          0,
          0
        )
      );

    } else {

      lanterns.setPixelColor(
        i,
        makeColor(
          0,
          255,
          0
        )
      );
    }
  }

  lanterns.show();
}

// ====================================================
// ST PATRICK'S DAY
// ====================================================

void updateStPatricks() {

  for (
    int i = 0;
    i < LED_COUNT;
    i++
  ) {

    float shimmer =
      random(75, 101) / 100.0;

    if (random(100) < 5) {

      // Gold sparkle
      lanterns.setPixelColor(
        i,
        makeColor(
          255,
          140,
          0
        )
      );

    } else {

      // Green
      lanterns.setPixelColor(
        i,
        makeColor(
          0,
          random(140, 256),
          random(0, 35),
          shimmer
        )
      );
    }
  }

  lanterns.show();
}

// ====================================================
// VALENTINE'S DAY
// ====================================================

void updateValentine() {

  float pulse =
    (
      sin(
        millis() / 700.0
      ) + 1.0
    ) / 2.0;

  pulse =
    0.55 +
    (pulse * 0.45);

  for (
    int i = 0;
    i < LED_COUNT;
    i++
  ) {

    if (i % 3 == 0) {

      lanterns.setPixelColor(
        i,
        makeColor(
          255,
          20,
          70,
          pulse
        )
      );

    } else if (i % 3 == 1) {

      lanterns.setPixelColor(
        i,
        makeColor(
          255,
          0,
          20,
          pulse
        )
      );

    } else {

      lanterns.setPixelColor(
        i,
        makeColor(
          255,
          70,
          120,
          pulse
        )
      );
    }
  }

  lanterns.show();
}

// ====================================================
// EASTER
// ====================================================

void updateEaster() {

  const int colors[8][3] = {

    {255, 90, 150},
    {130, 80, 255},
    {70, 150, 255},
    {255, 190, 50},

    {100, 255, 120},
    {255, 110, 180},
    {120, 200, 255},
    {200, 100, 255}
  };

  for (
    int i = 0;
    i < LED_COUNT;
    i++
  ) {

    lanterns.setPixelColor(
      i,
      makeColor(
        colors[i][0],
        colors[i][1],
        colors[i][2]
      )
    );
  }

  lanterns.show();
}

// ====================================================
// FOURTH OF JULY
// ====================================================

void updateJuly4() {

  for (
    int i = 0;
    i < LED_COUNT;
    i++
  ) {

    int position =
      i % 3;

    if (position == 0) {

      lanterns.setPixelColor(
        i,
        makeColor(
          255,
          0,
          0
        )
      );

    } else if (
      position == 1
    ) {

      lanterns.setPixelColor(
        i,
        makeColor(
          255,
          255,
          255
        )
      );

    } else {

      lanterns.setPixelColor(
        i,
        makeColor(
          0,
          40,
          255
        )
      );
    }
  }

  // Occasional white sparkle
  if (random(100) < 5) {

    int pixel =
      random(LED_COUNT);

    lanterns.setPixelColor(
      pixel,
      makeColor(
        255,
        255,
        255
      )
    );
  }

  lanterns.show();
}

// ====================================================
// THANKSGIVING
// ====================================================

void updateThanksgiving() {

  for (
    int i = 0;
    i < LED_COUNT;
    i++
  ) {

    float flicker =
      random(75, 101) / 100.0;

    switch (i % 4) {

      case 0:

        lanterns.setPixelColor(
          i,
          makeColor(
            255,
            55,
            0,
            flicker
          )
        );

        break;

      case 1:

        lanterns.setPixelColor(
          i,
          makeColor(
            255,
            130,
            0,
            flicker
          )
        );

        break;

      case 2:

        lanterns.setPixelColor(
          i,
          makeColor(
            170,
            25,
            0,
            flicker
          )
        );

        break;

      case 3:

        lanterns.setPixelColor(
          i,
          makeColor(
            255,
            180,
            25,
            flicker
          )
        );

        break;
    }
  }

  lanterns.show();
}

// ====================================================
// IGNITION
// ====================================================

void updateIgnition() {

  unsigned long elapsed =
    millis() - stateStartTime;

  float progress =
    (float)elapsed /
    IGNITION_TIME;

  if (progress >= 1.0) {

    lanternState =
      STATE_RUNNING;

    Serial.println(
      "Lanterns running."
    );

    return;
  }

  for (
    int i = 0;
    i < LED_COUNT;
    i++
  ) {

    float localProgress =
      progress -
      (i * 0.04);

    localProgress =
      constrain(
        localProgress,
        0.0,
        1.0
      );

    int level =
      localProgress * 180;

    lanterns.setPixelColor(
      i,
      fireColor(
        level,
        0.32
      )
    );
  }

  lanterns.show();
}

// ====================================================
// FADE OUT
// ====================================================

void updateFade() {

  unsigned long elapsed =
    millis() - stateStartTime;

  float progress =
    (float)elapsed /
    FADE_TIME;

  if (progress >= 1.0) {

    lanterns.clear();

    lanterns.show();

    lanternState =
      STATE_OFF;

    Serial.println(
      "Lanterns OFF"
    );

    return;
  }

  float remaining =
    1.0 - progress;

  for (
    int i = 0;
    i < LED_COUNT;
    i++
  ) {

    lanterns.setPixelColor(
      i,
      fireColor(
        150,
        0.25,
        remaining
      )
    );
  }

  lanterns.show();
}

// ====================================================
// UPDATE ACTIVE THEME
// ====================================================

void updateTheme() {

  switch (currentTheme) {

    case THEME_FIRE:
      updateFire();
      break;

    case THEME_HALLOWEEN:
      updateHalloween();
      break;

    case THEME_CHRISTMAS:
      updateChristmas();
      break;

    case THEME_STPATRICKS:
      updateStPatricks();
      break;

    case THEME_VALENTINE:
      updateValentine();
      break;

    case THEME_EASTER:
      updateEaster();
      break;

    case THEME_JULY4:
      updateJuly4();
      break;

    case THEME_THANKSGIVING:
      updateThanksgiving();
      break;
  }
}

// ====================================================
// UPDATE LANTERNS
// ====================================================

void updateLanterns() {

  if (
    lanternState ==
    STATE_OFF
  ) {
    return;
  }

  if (
    millis() -
    lastEffectUpdate <
    EFFECT_UPDATE_MS
  ) {
    return;
  }

  lastEffectUpdate =
    millis();

  if (
    lanternState ==
    STATE_IGNITING
  ) {

    updateIgnition();

  }

  else if (
    lanternState ==
    STATE_RUNNING
  ) {

    updateTheme();

  }

  else if (
    lanternState ==
    STATE_FADING
  ) {

    updateFade();
  }
}

// ====================================================
// TURN ON
// ====================================================

void turnOn() {

  initializeFire();

  lanternState =
    STATE_IGNITING;

  stateStartTime =
    millis();

  Serial.print(
    "Lanterns ON - "
  );

  Serial.println(
    themeName()
  );
}

// ====================================================
// TURN OFF
// ====================================================

void turnOff() {

  if (
    lanternState ==
    STATE_OFF
  ) {
    return;
  }

  lanternState =
    STATE_FADING;

  stateStartTime =
    millis();

  Serial.println(
    "Lanterns fading..."
  );
}

// ====================================================
// WEB PAGE
// ====================================================

String buildWebPage() {

  String page = R"rawliteral(
<!DOCTYPE html>
<html>
<head>

<meta charset="UTF-8">
<meta name="viewport"
content="width=device-width, initial-scale=1">

<title>Landscape Lanterns</title>

<style>

body {
  background:#10151c;
  color:white;
  font-family:Arial;
  text-align:center;
  margin:0;
  padding:20px;
}

.container {
  max-width:650px;
  margin:auto;
}

h1 {
  color:#ffd166;
}

.status {
  background:#1c2633;
  padding:15px;
  border-radius:12px;
  margin-bottom:20px;
}

.grid {
  display:grid;
  grid-template-columns:
    repeat(2,1fr);
  gap:10px;
}

button {
  border:0;
  border-radius:10px;
  padding:16px 8px;
  font-size:17px;
  font-weight:bold;
  cursor:pointer;
}

.fire {background:#ffb000;}
.halloween {background:#ff6a00;}
.christmas {background:#25a244;}
.patrick {background:#087f23;color:white;}
.valentine {background:#ff3b70;}
.easter {background:#a98df5;}
.july {background:#3282ff;color:white;}
.thanks {background:#9a641f;color:white;}

.power {
  margin-top:20px;
}

.on {
  background:#22c55e;
}

.off {
  background:#ef4444;
}

input[type=range] {
  width:80%;
}

</style>

</head>

<body>

<div class="container">

<h1>🏮 Landscape Lanterns</h1>

<div class="status">

Current Theme:
<strong>
)rawliteral";

  page += themeName();

  page += R"rawliteral(
</strong>

<br><br>

<a href="/on">
<button class="on">
ON
</button>
</a>

<a href="/off">
<button class="off">
OFF
</button>
</a>

</div>

<div class="grid">

<a href="/theme?id=0">
<button class="fire">
🔥 Classic Fire
</button>
</a>

<a href="/theme?id=1">
<button class="halloween">
🎃 Halloween
</button>
</a>

<a href="/theme?id=2">
<button class="christmas">
🎄 Christmas
</button>
</a>

<a href="/theme?id=3">
<button class="patrick">
☘️ St. Patrick's
</button>
</a>

<a href="/theme?id=4">
<button class="valentine">
💕 Valentine's
</button>
</a>

<a href="/theme?id=5">
<button class="easter">
🐰 Easter
</button>
</a>

<a href="/theme?id=6">
<button class="july">
🇺🇸 Fourth of July
</button>
</a>

<a href="/theme?id=7">
<button class="thanks">
🦃 Thanksgiving
</button>
</a>

</div>

<h2>Brightness</h2>

<form action="/brightness">

<input
type="range"
name="value"
min="20"
max="255"
value=")rawliteral";

  page +=
    String(masterBrightness);

  page += R"rawliteral(">

<br><br>

<button type="submit">
Set Brightness
</button>

</form>

<p>
Open this controller at:<br>
<strong>lanterns.local</strong>
</p>

</div>

</body>
</html>
)rawliteral";

  return page;
}

// ====================================================
// WEB HANDLERS
// ====================================================

void handleRoot() {

  server.send(
    200,
    "text/html; charset=utf-8",
    buildWebPage()
  );
}

void handleTheme() {

  if (
    server.hasArg("id")
  ) {

    int value =
      server.arg("id").toInt();

    if (
      value >= 0 &&
      value <= 7
    ) {

      currentTheme =
        (Theme)value;

      saveSettings();

      Serial.print(
        "Theme changed: "
      );

      Serial.println(
        themeName()
      );
    }
  }

  server.sendHeader(
    "Location",
    "/"
  );

  server.send(
    303
  );
}

void handleBrightness() {

  if (
    server.hasArg("value")
  ) {

    masterBrightness =
      server.arg(
        "value"
      ).toInt();

    masterBrightness =
      constrain(
        masterBrightness,
        20,
        255
      );

    saveSettings();

    Serial.print(
      "Brightness: "
    );

    Serial.println(
      masterBrightness
    );
  }

  server.sendHeader(
    "Location",
    "/"
  );

  server.send(
    303
  );
}

void setupWebServer() {

  server.on(
    "/",
    handleRoot
  );

  server.on(
    "/on",
    []() {

      turnOn();

      server.sendHeader(
        "Location",
        "/"
      );

      server.send(
        303
      );
    }
  );

  server.on(
    "/off",
    []() {

      turnOff();

      server.sendHeader(
        "Location",
        "/"
      );

      server.send(
        303
      );
    }
  );

  server.on(
    "/theme",
    handleTheme
  );

  server.on(
    "/brightness",
    handleBrightness
  );

  server.begin();

  Serial.println(
    "Web server started."
  );
}

// ====================================================
// SETUP
// ====================================================

void setup() {

  Serial.begin(115200);

  randomSeed(
    esp_random()
  );

  lanterns.begin();

  lanterns.clear();

  lanterns.show();

  preferences.begin(
    "lanterns",
    false
  );

  loadSettings();

  initializeFire();

  connectWiFi();

  setupWebServer();

  // ---------------- Alexa ----------------

  fauxmo.createServer(true);

  fauxmo.setPort(80);

  fauxmo.enable(true);

  fauxmo.addDevice(
    ALEXA_DEVICE
  );

  fauxmo.onSetState(
    [](
      unsigned char device_id,
      const char * device_name,
      bool state,
      unsigned char value
    ) {

      Serial.print(
        "Alexa command: "
      );

      Serial.print(
        device_name
      );

      if (state) {

        Serial.println(" ON");

        turnOn();

      } else {

        Serial.println(" OFF");

        turnOff();
      }
    }
  );

  Serial.println();
  Serial.println(
    "================================"
  );

  Serial.println(
    "Landscape Lantern Controller"
  );

  Serial.println(
    "================================"
  );

  Serial.print(
    "Theme: "
  );

  Serial.println(
    themeName()
  );

  Serial.print(
    "Brightness: "
  );

  Serial.println(
    masterBrightness
  );

  Serial.println(
    "Web: http://lanterns.local"
  );

  Serial.println(
    "Alexa: Landscape Lanterns"
  );

  Serial.println(
    "================================"
  );
}

// ====================================================
// LOOP
// ====================================================

void loop() {

  fauxmo.handle();

  server.handleClient();

  updateLanterns();
}
