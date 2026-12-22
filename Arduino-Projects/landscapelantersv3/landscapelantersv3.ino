#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <Adafruit_NeoPixel.h>
#include <fauxmoESP.h>
#include <time.h>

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

// Keep RGB because this is the order that worked
// correctly with your lantern LEDs.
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
// WEB SERVER
// Alexa owns port 80.
// Lantern webpage uses port 8080.
// ====================================================

WebServer server(8080);
Preferences preferences;

// ====================================================
// EASTERN TIME
// Automatically handles EST / EDT
// ====================================================

const char* TZ_INFO = "EST5EDT,M3.2.0/2,M11.1.0/2";

// ====================================================
// THEMES
// ====================================================

enum Theme {
  THEME_ICE = 0,
  THEME_FIRE,
  THEME_HALLOWEEN,
  THEME_CHRISTMAS,
  THEME_STPATRICKS,
  THEME_VALENTINE,
  THEME_EASTER,
  THEME_JULY4,
  THEME_THANKSGIVING
};

Theme currentTheme = THEME_FIRE;

// true  = date chooses theme
// false = manually selected theme
bool autoHoliday = true;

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
unsigned long lastDateCheck = 0;

const unsigned long EFFECT_UPDATE_MS = 40;
const unsigned long IGNITION_TIME = 1600;
const unsigned long FADE_TIME = 1800;

// ====================================================
// ICE EFFECT DATA
// ====================================================

float iceBrightness[LED_COUNT];
float iceTarget[LED_COUNT];

unsigned long iceFlashUntil[LED_COUNT];

int sparklePosition = -1;
unsigned long lastIceSparkle = 0;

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

    case THEME_ICE:
      return "Ice";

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

  preferences.putBool(
    "auto",
    autoHoliday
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
    savedTheme < THEME_ICE ||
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

  autoHoliday =
    preferences.getBool(
      "auto",
      true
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

  Serial.print("Connecting to WiFi");

  while (
    WiFi.status() != WL_CONNECTED
  ) {

    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("WiFi connected!");

  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());

  if (MDNS.begin(HOSTNAME)) {

    MDNS.addService(
      "http",
      "tcp",
      8080
    );

    Serial.println("mDNS started.");
    Serial.println(
      "Open: http://lanterns.local:8080"
    );

  } else {

    Serial.println("mDNS failed.");
  }
}

// ====================================================
// TIME / NTP
// ====================================================

void setupTime() {

  configTzTime(
    TZ_INFO,
    "pool.ntp.org",
    "time.nist.gov"
  );

  Serial.print(
    "Getting date/time"
  );

  struct tm timeinfo;

  int attempts = 0;

  while (
    !getLocalTime(&timeinfo) &&
    attempts < 20
  ) {

    Serial.print(".");
    delay(500);
    attempts++;
  }

  Serial.println();

  if (attempts < 20) {

    Serial.println(
      "Clock synchronized."
    );

  } else {

    Serial.println(
      "Could not synchronize clock."
    );
  }
}

// ====================================================
// CURRENT DATE STRING
// ====================================================

String currentDateString() {

  struct tm timeinfo;

  if (!getLocalTime(&timeinfo)) {
    return "Time unavailable";
  }

  char buffer[40];

  strftime(
    buffer,
    sizeof(buffer),
    "%B %d, %Y",
    &timeinfo
  );

  return String(buffer);
}

// ====================================================
// DAYS IN MONTH
// ====================================================

int daysInMonth(
  int month,
  int year
) {

  if (
    month == 4 ||
    month == 6 ||
    month == 9 ||
    month == 11
  ) {
    return 30;
  }

  if (month == 2) {

    bool leap =
      (
        year % 4 == 0 &&
        year % 100 != 0
      )
      ||
      (
        year % 400 == 0
      );

    return leap ? 29 : 28;
  }

  return 31;
}

// ====================================================
// DATE -> DAY OF YEAR
// ====================================================

int dayOfYear(
  int month,
  int day,
  int year
) {

  int total = day;

  for (
    int m = 1;
    m < month;
    m++
  ) {

    total +=
      daysInMonth(m, year);
  }

  return total;
}

// ====================================================
// CALCULATE EASTER
// Gregorian Easter algorithm
// ====================================================

void calculateEaster(
  int year,
  int &month,
  int &day
) {

  int a = year % 19;
  int b = year / 100;
  int c = year % 100;

  int d = b / 4;
  int e = b % 4;

  int f =
    (b + 8) / 25;

  int g =
    (b - f + 1) / 3;

  int h =
    (
      19 * a +
      b -
      d -
      g +
      15
    ) % 30;

  int i = c / 4;
  int k = c % 4;

  int l =
    (
      32 +
      2 * e +
      2 * i -
      h -
      k
    ) % 7;

  int m =
    (
      a +
      11 * h +
      22 * l
    ) / 451;

  month =
    (
      h +
      l -
      7 * m +
      114
    ) / 31;

  day =
    (
      (
        h +
        l -
        7 * m +
        114
      ) % 31
    ) + 1;
}

// ====================================================
// THANKSGIVING DATE
// Fourth Thursday in November
// ====================================================

int thanksgivingDay(int year) {

  struct tm t = {};

  t.tm_year = year - 1900;
  t.tm_mon = 10;     // November
  t.tm_mday = 1;
  t.tm_hour = 12;

  mktime(&t);

  // Sunday=0 ... Thursday=4

  int firstThursday =
    1 +
    (
      4 -
      t.tm_wday +
      7
    ) % 7;

  return firstThursday + 21;
}

// ====================================================
// AUTOMATIC HOLIDAY THEME
// ====================================================

Theme determineHolidayTheme() {

  struct tm timeinfo;

  if (!getLocalTime(&timeinfo)) {

    // Keep existing theme if time fails.
    return currentTheme;
  }

  int year =
    timeinfo.tm_year + 1900;

  int month =
    timeinfo.tm_mon + 1;

  int day =
    timeinfo.tm_mday;

  int today =
    dayOfYear(
      month,
      day,
      year
    );

  // ----------------------------
  // ICE
  // January 1 - February 7
  // ----------------------------

  if (
    month == 1 ||
    (
      month == 2 &&
      day <= 7
    )
  ) {

    return THEME_ICE;
  }

  // ----------------------------
  // VALENTINE
  // February 8 - 14
  // ----------------------------

  if (
    month == 2 &&
    day >= 8 &&
    day <= 14
  ) {

    return THEME_VALENTINE;
  }

  // ----------------------------
  // ST PATRICK
  // March 10 - 17
  // ----------------------------

  if (
    month == 3 &&
    day >= 10 &&
    day <= 17
  ) {

    return THEME_STPATRICKS;
  }

  // ----------------------------
  // EASTER
  // March 18 through Easter
  // ----------------------------

  int easterMonth;
  int easterDay;

  calculateEaster(
    year,
    easterMonth,
    easterDay
  );

  int easterDOY =
    dayOfYear(
      easterMonth,
      easterDay,
      year
    );

  int march18 =
    dayOfYear(
      3,
      18,
      year
    );

  if (
    today >= march18 &&
    today <= easterDOY
  ) {

    return THEME_EASTER;
  }

  // ----------------------------
  // FOURTH OF JULY
  // June 28 - July 7
  // ----------------------------

  int june28 =
    dayOfYear(
      6,
      28,
      year
    );

  int july7 =
    dayOfYear(
      7,
      7,
      year
    );

  if (
    today >= june28 &&
    today <= july7
  ) {

    return THEME_JULY4;
  }

  // ----------------------------
  // HALLOWEEN
  // October
  // ----------------------------

  if (month == 10) {

    return THEME_HALLOWEEN;
  }

  // ----------------------------
  // THANKSGIVING / CHRISTMAS
  // ----------------------------

  if (month == 11) {

    int turkeyDay =
      thanksgivingDay(year);

    if (day <= turkeyDay) {

      return
        THEME_THANKSGIVING;

    } else {

      return
        THEME_CHRISTMAS;
    }
  }

  if (month == 12) {

    return THEME_CHRISTMAS;
  }

  // Everything else
  return THEME_FIRE;
}

// ====================================================
// CHECK AUTO THEME
// ====================================================

void checkAutoTheme() {

  if (!autoHoliday) {
    return;
  }

  Theme desired =
    determineHolidayTheme();

  if (
    desired != currentTheme
  ) {

    currentTheme = desired;

    initializeFire();

    saveSettings();

    Serial.print(
      "Automatic theme changed to: "
    );

    Serial.println(
      themeName()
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
      random(25, 48) /
      100.0;
  }
}

// ====================================================
// ICE INITIALIZATION
// ====================================================

void initializeIce() {

  for (
    int i = 0;
    i < LED_COUNT;
    i++
  ) {

    iceBrightness[i] =
      random(35, 80);

    iceTarget[i] =
      random(40, 100);

    iceFlashUntil[i] = 0;
  }

  sparklePosition = -1;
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

  return makeColor(
    brightness,
    brightness * warmth,
    brightness * 0.008,
    scale
  );
}

// ====================================================
// ICE EFFECT
// ====================================================

void updateIce() {

  for (
    int i = 0;
    i < LED_COUNT;
    i++
  ) {

    // Pick new shimmer target
    if (random(100) < 8) {

      iceTarget[i] =
        random(35, 105);
    }

    // Smoothly move toward target
    if (
      iceBrightness[i] <
      iceTarget[i]
    ) {

      iceBrightness[i] +=
        random(1, 4);

    } else if (
      iceBrightness[i] >
      iceTarget[i]
    ) {

      iceBrightness[i] -=
        random(1, 4);
    }

    iceBrightness[i] =
      constrain(
        iceBrightness[i],
        25,
        120
      );

    // Random crystal flash
    if (
      random(1000) < 5 &&
      millis() >
      iceFlashUntil[i]
    ) {

      iceFlashUntil[i] =
        millis() +
        random(70, 170);
    }

    if (
      millis() <
      iceFlashUntil[i]
    ) {

      // Brilliant white twinkle
      lanterns.setPixelColor(
        i,
        makeColor(
          255,
          255,
          255
        )
      );

    } else {

      int level =
        iceBrightness[i];

      // Pale icy blue
      lanterns.setPixelColor(
        i,
        makeColor(
          level * 0.35,
          level * 0.75,
          level
        )
      );
    }
  }

  // --------------------------------
  // Occasional traveling sparkle
  // --------------------------------

  if (
    sparklePosition < 0 &&
    millis() -
    lastIceSparkle >
    5000 &&
    random(100) < 3
  ) {

    sparklePosition = 0;

    lastIceSparkle =
      millis();
  }

  static unsigned long
    sparkleStepTime = 0;

  if (
    sparklePosition >= 0 &&
    millis() -
    sparkleStepTime >
    90
  ) {

    sparkleStepTime =
      millis();

    if (
      sparklePosition <
      LED_COUNT
    ) {

      lanterns.setPixelColor(
        sparklePosition,
        makeColor(
          255,
          255,
          255
        )
      );

      sparklePosition++;

    } else {

      sparklePosition = -1;

      lastIceSparkle =
        millis();
    }
  }

  lanterns.show();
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
          random(44, 58) /
          100.0;

      }

      else if (event < 17) {

        targetBrightness[i] =
          random(55, 105);

        flameWarmth[i] =
          random(20, 30) /
          100.0;

      }

      else {

        flameWarmth[i] =
          random(27, 43) /
          100.0;
      }
    }

    if (
      currentBrightness[i] <
      targetBrightness[i]
    ) {

      currentBrightness[i] +=
        random(1, 5);

    } else if (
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
      random(75, 101) /
      100.0;

    if (i % 2 == 0) {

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
    millis() -
    lastPatternChange >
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
// ST PATRICK'S
// ====================================================

void updateStPatricks() {

  for (
    int i = 0;
    i < LED_COUNT;
    i++
  ) {

    float shimmer =
      random(75, 101) /
      100.0;

    if (random(100) < 5) {

      lanterns.setPixelColor(
        i,
        makeColor(
          255,
          140,
          0
        )
      );

    } else {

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
// VALENTINE'S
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
    pulse * 0.45;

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

    } else if (
      i % 3 == 1
    ) {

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
      random(75, 101) /
      100.0;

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

      default:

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
// UPDATE THEME
// ====================================================

void updateTheme() {

  switch (currentTheme) {

    case THEME_ICE:
      updateIce();
      break;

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

  switch (lanternState) {

    case STATE_IGNITING:
      updateIgnition();
      break;

    case STATE_RUNNING:
      updateTheme();
      break;

    case STATE_FADING:
      updateFade();
      break;

    default:
      break;
  }
}

// ====================================================
// TURN ON
// ====================================================

void turnOn() {

  checkAutoTheme();

  initializeFire();
  initializeIce();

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

<meta
name="viewport"
content="width=device-width, initial-scale=1">

<title>Landscape Lanterns</title>

<style>

body {
  background:#10151c;
  color:white;
  font-family:Arial,sans-serif;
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
  padding:18px;
  border-radius:15px;
  margin-bottom:20px;
  line-height:1.7;
}

.grid {
  display:grid;
  grid-template-columns:
    repeat(2,1fr);
  gap:10px;
}

button {
  width:100%;
  border:0;
  border-radius:10px;
  padding:16px 8px;
  font-size:17px;
  font-weight:bold;
  cursor:pointer;
}

.auto {
  background:#1677ff;
  color:white;
  margin-bottom:12px;
}

.ice {
  background:#82d8ff;
}

.fire {
  background:#ffb000;
}

.halloween {
  background:#ff6a00;
}

.christmas {
  background:#25a244;
}

.patrick {
  background:#087f23;
  color:white;
}

.valentine {
  background:#ff3b70;
}

.easter {
  background:#a98df5;
}

.july {
  background:#3282ff;
  color:white;
}

.thanks {
  background:#9a641f;
  color:white;
}

.on {
  background:#22c55e;
}

.off {
  background:#ef4444;
}

.powerGrid {
  display:grid;
  grid-template-columns:1fr 1fr;
  gap:12px;
  margin-top:15px;
}

.slider {
  margin-top:25px;
  background:#1c2633;
  padding:18px;
  border-radius:15px;
}

input[type=range] {
  width:90%;
}

.small {
  opacity:.75;
  font-size:14px;
}

</style>

</head>

<body>

<div class="container">

<h1>🏮 Landscape Lanterns</h1>

<div class="status">

<strong>Mode:</strong>
)rawliteral";

  if (autoHoliday) {

    page +=
      "📅 Auto Holiday";

  } else {

    page +=
      "🎛️ Manual";
  }

  page += "<br>";

  page +=
    "<strong>Date:</strong> ";

  page +=
    currentDateString();

  page += "<br>";

  page +=
    "<strong>Current Theme:</strong> ";

  page +=
    themeName();

  page += R"rawliteral(

<div class="powerGrid">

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

</div>

<a href="/auto">
<button class="auto">
📅 Auto Holiday
</button>
</a>

<div class="grid">

<a href="/theme?id=0">
<button class="ice">
❄️ Ice
</button>
</a>

<a href="/theme?id=1">
<button class="fire">
🔥 Classic Fire
</button>
</a>

<a href="/theme?id=2">
<button class="halloween">
🎃 Halloween
</button>
</a>

<a href="/theme?id=3">
<button class="christmas">
🎄 Christmas
</button>
</a>

<a href="/theme?id=4">
<button class="patrick">
☘️ St. Patrick's
</button>
</a>

<a href="/theme?id=5">
<button class="valentine">
💕 Valentine's
</button>
</a>

<a href="/theme?id=6">
<button class="easter">
🐰 Easter
</button>
</a>

<a href="/theme?id=7">
<button class="july">
🇺🇸 Fourth of July
</button>
</a>

<a href="/theme?id=8">
<button class="thanks">
🦃 Thanksgiving
</button>
</a>

</div>

<div class="slider">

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

</div>

<p class="small">
http://lanterns.local:8080
</p>

</div>

</body>
</html>
)rawliteral";

  return page;
}

// ====================================================
// ROOT
// ====================================================

void handleRoot() {

  server.send(
    200,
    "text/html; charset=utf-8",
    buildWebPage()
  );
}

// ====================================================
// MANUAL THEME
// ====================================================

void handleTheme() {

  if (
    server.hasArg("id")
  ) {

    int value =
      server.arg("id").toInt();

    if (
      value >= 0 &&
      value <= 8
    ) {

      autoHoliday = false;

      currentTheme =
        (Theme)value;

      initializeFire();
      initializeIce();

      saveSettings();

      Serial.print(
        "Manual theme: "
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

  server.send(303);
}

// ====================================================
// AUTO MODE
// ====================================================

void handleAuto() {

  autoHoliday = true;

  currentTheme =
    determineHolidayTheme();

  initializeFire();
  initializeIce();

  saveSettings();

  Serial.print(
    "Auto Holiday ON - "
  );

  Serial.println(
    themeName()
  );

  server.sendHeader(
    "Location",
    "/"
  );

  server.send(303);
}

// ====================================================
// BRIGHTNESS
// ====================================================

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

  server.send(303);
}

// ====================================================
// WEB SERVER
// ====================================================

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

      server.send(303);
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

      server.send(303);
    }
  );

  server.on(
    "/auto",
    handleAuto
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
    "Web server started on port 8080."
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
  initializeIce();

  connectWiFi();

  setupTime();

  // Select today's theme immediately
  if (autoHoliday) {

    currentTheme =
      determineHolidayTheme();

    saveSettings();
  }

  setupWebServer();

  // --------------------------------
  // Alexa gets port 80
  // --------------------------------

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
    " Landscape Lantern Controller"
  );

  Serial.println(
    "================================"
  );

  Serial.print(
    "Mode: "
  );

  Serial.println(
    autoHoliday
      ? "AUTO HOLIDAY"
      : "MANUAL"
  );

  Serial.print(
    "Date: "
  );

  Serial.println(
    currentDateString()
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
    "Web: http://lanterns.local:8080"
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

  // Check calendar once per minute.
  if (
    millis() -
    lastDateCheck >
    60000
  ) {

    lastDateCheck =
      millis();

    checkAutoTheme();
  }
}
