#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <Adafruit_NeoPixel.h>
#include <fauxmoESP.h>
#include <time.h>

// =====================================================
// WIFI
// =====================================================

#define WIFI_SSID     "YOUR_WIFI_SSID"
#define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"

#define HOSTNAME "lanterns"

// =====================================================
// LED SETUP
// =====================================================

#define LED_PIN   5
#define MAX_LED_COUNT 50
#define LED_COUNT MAX_LED_COUNT
int activeLanternCount = 8;

// This RGB order is the one that worked correctly
// with your lantern LEDs.
Adafruit_NeoPixel lanterns(
  LED_COUNT,
  LED_PIN,
  NEO_RGB + NEO_KHZ800
);

// =====================================================
// ALEXA
// =====================================================

fauxmoESP fauxmo;
#define ALEXA_DEVICE "Landscape Lanterns"

// Alexa uses port 80.
// Web app uses port 8080.
WebServer server(8080);

// =====================================================
// SAVED SETTINGS
// =====================================================

Preferences preferences;

// =====================================================
// EASTERN TIME
// Handles EST / EDT automatically
// =====================================================

const char* TZ_INFO =
  "EST5EDT,M3.2.0/2,M11.1.0/2";

// =====================================================
// THEMES
// =====================================================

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

bool autoHoliday = true;

// =====================================================
// LANTERN STATE
// =====================================================

enum LanternState {
  STATE_OFF,
  STATE_IGNITING,
  STATE_RUNNING,
  STATE_FADING
};

LanternState lanternState = STATE_OFF;

bool lightsAreOn = false;
bool savedPowerState = false;

// =====================================================
// EFFECT VARIABLES
// =====================================================

int currentBrightness[LED_COUNT];
int targetBrightness[LED_COUNT];

float flameWarmth[LED_COUNT];

float iceBrightness[LED_COUNT];
float iceTarget[LED_COUNT];

unsigned long iceFlashUntil[LED_COUNT];

int sparklePosition = -1;

int masterBrightness = 200;

unsigned long lastEffectUpdate = 0;
unsigned long stateStartTime = 0;
unsigned long lastPatternChange = 0;
unsigned long lastDateCheck = 0;
unsigned long lastIceSparkle = 0;

const unsigned long EFFECT_UPDATE_MS = 40;
const unsigned long IGNITION_TIME = 1600;
const unsigned long FADE_TIME = 1800;

// =====================================================
// WIFI RELIABILITY
// =====================================================

unsigned long lastWiFiCheck = 0;
unsigned long wifiLostSince = 0;
unsigned long lastReconnectAttempt = 0;
bool wifiWasConnected = false;

const unsigned long WIFI_CHECK_INTERVAL = 10000;
const unsigned long WIFI_RECONNECT_INTERVAL = 5000;

// Real network watchdog.
// WiFi.status() can remain WL_CONNECTED even when the ESP32 network
// stack has stopped passing traffic. We therefore make a small,
// periodic outbound TCP connection to prove packets are actually moving.
unsigned long lastNetworkHealthCheck = 0;
unsigned long networkRecoveryStarted = 0;
int networkHealthFailures = 0;
bool networkRecoveryInProgress = false;

const unsigned long NETWORK_HEALTH_INTERVAL = 60000;   // test once per minute
const int NETWORK_FAILURE_LIMIT = 5;                   // require 5 consecutive failed tests before WiFi reset
const unsigned long NETWORK_REBOOT_TIMEOUT = 120000;   // allow 2 minutes for recovery before full reboot

// =====================================================
// FORWARD DECLARATIONS
// Prevent older Arduino versions from getting grumpy.
// =====================================================

void initializeFire();
void initializeIce();
void checkAutoTheme();
Theme determineHolidayTheme();
void turnOn();
void turnOff();
void updateLanterns();
void saveSettings();
void checkWiFiConnection();

// =====================================================
// COLOR HELPER
// =====================================================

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

// =====================================================
// THEME NAME
// =====================================================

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

// =====================================================
// SAVE SETTINGS
// =====================================================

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

  preferences.putInt(
    "count",
    activeLanternCount
  );

  preferences.putBool(
    "power",
    savedPowerState
  );
}

// =====================================================
// LOAD SETTINGS
// =====================================================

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

  activeLanternCount =
    constrain(
      preferences.getInt("count", 8),
      1,
      MAX_LED_COUNT
    );

  savedPowerState =
    preferences.getBool(
      "power",
      false
    );
}

// =====================================================
// WIFI
// =====================================================

void connectWiFi() {

  WiFi.mode(WIFI_STA);

  // Disable WiFi power saving. This improves long-running
  // connections for Alexa, mDNS, and the phone web app.
  WiFi.setSleep(false);

  // Let the ESP32 reconnect automatically when possible.
  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);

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

// =====================================================
// WIFI CONNECTION MONITOR
// Non-blocking. LED effects continue while WiFi recovers.
// =====================================================

void checkWiFiConnection() {

  unsigned long now = millis();

  if (
    now - lastWiFiCheck <
    WIFI_CHECK_INTERVAL
  ) {
    return;
  }

  lastWiFiCheck = now;

  if (WiFi.status() == WL_CONNECTED) {

    if (!wifiWasConnected) {

      wifiWasConnected = true;
      wifiLostSince = 0;

      Serial.println();
      Serial.println("WiFi connected/recovered.");
      Serial.print("IP address: ");
      Serial.println(WiFi.localIP());

      // Rebuild mDNS after a WiFi recovery so
      // lanterns.local starts resolving again.
      MDNS.end();

      if (MDNS.begin(HOSTNAME)) {
        MDNS.addService("http", "tcp", 8080);
        Serial.println("mDNS restarted.");
      } else {
        Serial.println("mDNS restart failed.");
      }
    }

    Serial.print("WiFi OK | IP: ");
    Serial.print(WiFi.localIP());
    Serial.print(" | RSSI: ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm");

    return;
  }

  // WiFi is down.
  if (wifiWasConnected) {
    wifiWasConnected = false;
    wifiLostSince = now;

    Serial.println();
    Serial.println("*** WiFi connection LOST ***");
  }

  // Do not block the ESP32 waiting for WiFi.
  // Retry periodically while Alexa/LED/web tasks keep running.
  if (
    now - lastReconnectAttempt >=
    WIFI_RECONNECT_INTERVAL
  ) {

    lastReconnectAttempt = now;

    Serial.println("Attempting WiFi reconnect...");

    WiFi.reconnect();
  }
}


// =====================================================
// REAL NETWORK HEALTH WATCHDOG
// Detects the "zombie WiFi" condition where WiFi.status()
// still says connected but the ESP32 no longer answers ping,
// Alexa, or the web interface.
//
// It tests two independent Internet endpoints. One successful
// connection is enough to consider the network healthy.
// =====================================================

bool networkTrafficIsHealthy() {

  if (WiFi.status() != WL_CONNECTED) {
    return false;
  }

  const IPAddress testHosts[] = {
    IPAddress(1, 1, 1, 1),   // Cloudflare
    IPAddress(8, 8, 8, 8)    // Google
  };

  const uint16_t testPorts[] = {
    80,
    53
  };

  for (int i = 0; i < 2; i++) {

    WiFiClient client;
    client.setTimeout(2);

    Serial.print("Network test ");
    Serial.print(testHosts[i]);
    Serial.print(":");
    Serial.print(testPorts[i]);
    Serial.print(" ... ");

    if (client.connect(testHosts[i], testPorts[i])) {

      Serial.println("OK");
      client.stop();
      return true;
    }

    Serial.println("failed");
    client.stop();
  }

  return false;
}

void restartWiFiInterface() {

  Serial.println();
  Serial.println("*** NETWORK WATCHDOG: traffic appears frozen ***");
  Serial.println("Restarting WiFi interface...");

  networkRecoveryInProgress = true;
  networkRecoveryStarted = millis();

  wifiWasConnected = false;

  // Drop the radio connection without erasing saved credentials.
  WiFi.disconnect(false, false);
  delay(250);

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);
  WiFi.setHostname(HOSTNAME);

  WiFi.begin(
    WIFI_SSID,
    WIFI_PASSWORD
  );

  networkHealthFailures = 0;
}

void checkNetworkHealth() {

  unsigned long now = millis();

  // If a forced recovery is underway, give WiFi time to return.
  if (networkRecoveryInProgress) {

    if (WiFi.status() == WL_CONNECTED) {

      // Wait a few seconds after association before testing traffic.
      if (now - networkRecoveryStarted >= 5000) {

        if (networkTrafficIsHealthy()) {

          Serial.println("Network watchdog: recovery successful.");

          networkRecoveryInProgress = false;
          networkHealthFailures = 0;
          wifiWasConnected = true;

          MDNS.end();

          if (MDNS.begin(HOSTNAME)) {
            MDNS.addService("http", "tcp", 8080);
            Serial.println("mDNS restarted after watchdog recovery.");
          }

          Serial.print("Recovered IP: ");
          Serial.println(WiFi.localIP());
        }
      }
    }

    // If the interface reset cannot restore real traffic,
    // reboot the ESP32. We already proved a physical reset
    // restores this particular failure on your controller.
    if (
      networkRecoveryInProgress &&
      now - networkRecoveryStarted >= NETWORK_REBOOT_TIMEOUT
    ) {

      Serial.println();
      Serial.println("*** NETWORK WATCHDOG: recovery failed ***");
      Serial.println("WATCHDOG: full ESP32 restart. Saved power state will be restored.");
      Serial.flush();
      delay(100);
      ESP.restart();
    }

    return;
  }

  if (now - lastNetworkHealthCheck < NETWORK_HEALTH_INTERVAL) {
    return;
  }

  lastNetworkHealthCheck = now;

  // Normal WiFi disconnects are handled by checkWiFiConnection().
  if (WiFi.status() != WL_CONNECTED) {
    return;
  }

  if (networkTrafficIsHealthy()) {

    networkHealthFailures = 0;
    Serial.println("Network watchdog: traffic healthy.");

  } else {

    networkHealthFailures++;

    Serial.print("Network watchdog failure ");
    Serial.print(networkHealthFailures);
    Serial.print("/");
    Serial.println(NETWORK_FAILURE_LIMIT);

    if (networkHealthFailures >= NETWORK_FAILURE_LIMIT) {
      restartWiFiInterface();
    }
  }
}

// =====================================================
// TIME
// =====================================================

void setupTime() {

  configTzTime(
    TZ_INFO,
    "pool.ntp.org",
    "time.nist.gov"
  );

  Serial.print("Getting date/time");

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

// =====================================================
// DATE STRING
// =====================================================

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

// =====================================================
// DAYS IN MONTH
// =====================================================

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

// =====================================================
// DAY OF YEAR
// =====================================================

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
      daysInMonth(
        m,
        year
      );
  }

  return total;
}

// =====================================================
// EASTER CALCULATION
// =====================================================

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

// =====================================================
// THANKSGIVING
// Fourth Thursday of November
// =====================================================

int thanksgivingDay(int year) {

  struct tm t = {};

  t.tm_year = year - 1900;
  t.tm_mon = 10;
  t.tm_mday = 1;
  t.tm_hour = 12;

  mktime(&t);

  int firstThursday =
    1 +
    (
      4 -
      t.tm_wday +
      7
    ) % 7;

  return firstThursday + 21;
}

// =====================================================
// DETERMINE AUTOMATIC THEME
// =====================================================

Theme determineHolidayTheme() {

  struct tm timeinfo;

  if (!getLocalTime(&timeinfo)) {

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

  // Jan 1 through Feb 7
  if (
    month == 1 ||
    (
      month == 2 &&
      day <= 7
    )
  ) {

    return THEME_ICE;
  }

  // Feb 8 through Feb 14
  if (
    month == 2 &&
    day >= 8 &&
    day <= 14
  ) {

    return THEME_VALENTINE;
  }

  // March 10 through March 17
  if (
    month == 3 &&
    day >= 10 &&
    day <= 17
  ) {

    return THEME_STPATRICKS;
  }

  // Easter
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

  // June 28 through July 7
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

  // October
  if (month == 10) {

    return THEME_HALLOWEEN;
  }

  // November
  if (month == 11) {

    int turkeyDay =
      thanksgivingDay(year);

    if (day <= turkeyDay) {

      return THEME_THANKSGIVING;

    } else {

      return THEME_CHRISTMAS;
    }
  }

  // December
  if (month == 12) {

    return THEME_CHRISTMAS;
  }

  // Everything else
  return THEME_FIRE;
}

// =====================================================
// AUTO THEME CHECK
// =====================================================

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
    initializeIce();

    saveSettings();

    Serial.print(
      "Automatic theme changed to: "
    );

    Serial.println(
      themeName()
    );
  }
}

// =====================================================
// FIRE INITIALIZATION
// =====================================================

void initializeFire() {

  for (
    int i = 0;
    i < activeLanternCount;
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

// =====================================================
// ICE INITIALIZATION
// =====================================================

void initializeIce() {

  for (
    int i = 0;
    i < activeLanternCount;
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

// =====================================================
// FIRE COLOR
// =====================================================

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

// =====================================================
// ICE EFFECT
// =====================================================

void updateIce() {

  for (
    int i = 0;
    i < activeLanternCount;
    i++
  ) {

    if (random(100) < 8) {

      iceTarget[i] =
        random(35, 105);
    }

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

    // Random ice crystal flash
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

  // Occasional traveling ice sparkle
  if (
    sparklePosition < 0 &&
    millis() -
    lastIceSparkle >
    5000 &&
    random(100) < 3
  ) {

    sparklePosition = 0;
    lastIceSparkle = millis();
  }

  static unsigned long
    sparkleStepTime = 0;

  if (
    sparklePosition >= 0 &&
    millis() -
    sparkleStepTime >
    90
  ) {

    sparkleStepTime = millis();

    if (
      sparklePosition <
      activeLanternCount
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
      lastIceSparkle = millis();
    }
  }

  lanterns.show();
}

// =====================================================
// CLASSIC FIRE
// =====================================================

void updateFire() {

  for (
    int i = 0;
    i < activeLanternCount;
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

// =====================================================
// HALLOWEEN
// =====================================================

void updateHalloween() {

  for (
    int i = 0;
    i < activeLanternCount;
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
      random(activeLanternCount);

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

// =====================================================
// CHRISTMAS
// =====================================================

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
    i < activeLanternCount;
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

// =====================================================
// ST PATRICK'S DAY
// =====================================================

void updateStPatricks() {

  for (
    int i = 0;
    i < activeLanternCount;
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

// =====================================================
// VALENTINE'S DAY
// =====================================================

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
    i < activeLanternCount;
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

// =====================================================
// EASTER
// =====================================================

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
    i < activeLanternCount;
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

// =====================================================
// FOURTH OF JULY
// =====================================================

void updateJuly4() {

  for (
    int i = 0;
    i < activeLanternCount;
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
      random(activeLanternCount);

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

// =====================================================
// THANKSGIVING
// =====================================================

void updateThanksgiving() {

  for (
    int i = 0;
    i < activeLanternCount;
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

// =====================================================
// IGNITION
// =====================================================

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
    i < activeLanternCount;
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

// =====================================================
// FADE OUT
// =====================================================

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
    i < activeLanternCount;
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

// =====================================================
// UPDATE CURRENT THEME
// =====================================================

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

// =====================================================
// UPDATE LANTERNS
// =====================================================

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

// =====================================================
// TURN ON
// =====================================================

void turnOn() {

  // Don't restart the ignition animation if Alexa
  // sends duplicate ON commands.
  if (
    lanternState == STATE_RUNNING ||
    lanternState == STATE_IGNITING
  ) {

    lightsAreOn = true;

    if (!savedPowerState) {
      savedPowerState = true;
      saveSettings();
      Serial.println("POWER: saved ON state.");
    }

    return;
  }

  lightsAreOn = true;

  if (!savedPowerState) {
    savedPowerState = true;
    saveSettings();
    Serial.println("POWER: saved ON state.");
  }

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

// =====================================================
// TURN OFF
// =====================================================

void turnOff() {

  lightsAreOn = false;

  if (savedPowerState) {
    savedPowerState = false;
    saveSettings();
    Serial.println("POWER: saved OFF state.");
  }

  if (
    lanternState ==
    STATE_OFF ||
    lanternState ==
    STATE_FADING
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

// =====================================================
// ADJUSTABLE LANTERN COUNT
// =====================================================

void clearInactiveLanterns() {
  for (int i = activeLanternCount; i < MAX_LED_COUNT; i++) {
    lanterns.setPixelColor(i, 0);
  }
  lanterns.show();
}

void apiLanternCount() {
  if (!server.hasArg("value")) {
    server.send(400, "text/plain", "Missing lantern count");
    return;
  }

  int requested = server.arg("value").toInt();
  if (requested < 1 || requested > MAX_LED_COUNT) {
    server.send(400, "text/plain", "Lantern count must be 1-50");
    return;
  }

  activeLanternCount = requested;
  initializeFire();
  initializeIce();
  clearInactiveLanterns();
  saveSettings();

  Serial.print("Active lantern count: ");
  Serial.println(activeLanternCount);

  server.send(200, "text/plain", "OK");
}


// =====================================================
// JSON STATUS API
// =====================================================

void handleStatus() {

  String json = "{";

  json += "\"online\":true,";

  json += "\"power\":";
  json +=
    lightsAreOn
      ? "true,"
      : "false,";

  json += "\"auto\":";
  json +=
    autoHoliday
      ? "true,"
      : "false,";

  json += "\"theme\":\"";
  json += themeName();
  json += "\",";

  json += "\"themeId\":";
  json +=
    String(
      (int)currentTheme
    );
  json += ",";

  json += "\"brightness\":";
  json +=
    String(
      masterBrightness
    );
  json += ",";

  json += "\"lanternCount\":";
  json += String(activeLanternCount);
  json += ",";

  json += "\"date\":\"";
  json += currentDateString();
  json += "\"";

  json += "}";

  server.send(
    200,
    "application/json; charset=utf-8",
    json
  );
}

// =====================================================
// API POWER
// =====================================================

void apiPower() {

  if (
    !server.hasArg("state")
  ) {

    server.send(
      400,
      "text/plain",
      "Missing state"
    );

    return;
  }

  String state =
    server.arg("state");

  if (state == "on") {

    turnOn();

  } else if (
    state == "off"
  ) {

    turnOff();

  } else {

    server.send(
      400,
      "text/plain",
      "Invalid state"
    );

    return;
  }

  server.send(
    200,
    "text/plain",
    "OK"
  );
}

// =====================================================
// API THEME
// =====================================================

void apiTheme() {

  if (
    !server.hasArg("id")
  ) {

    server.send(
      400,
      "text/plain",
      "Missing theme"
    );

    return;
  }

  int value =
    server.arg("id").toInt();

  if (
    value < 0 ||
    value > 8
  ) {

    server.send(
      400,
      "text/plain",
      "Invalid theme"
    );

    return;
  }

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

  server.send(
    200,
    "text/plain",
    "OK"
  );
}

// =====================================================
// API AUTO HOLIDAY
// =====================================================

void apiAuto() {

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

  server.send(
    200,
    "text/plain",
    "OK"
  );
}

// =====================================================
// API BRIGHTNESS
// =====================================================

void apiBrightness() {

  if (
    !server.hasArg("value")
  ) {

    server.send(
      400,
      "text/plain",
      "Missing brightness"
    );

    return;
  }

  masterBrightness =
    constrain(
      server
        .arg("value")
        .toInt(),
      20,
      255
    );

  saveSettings();

  server.send(
    200,
    "text/plain",
    "OK"
  );
}

// =====================================================
// IPHONE WEB APP
// =====================================================

String buildWebPage() {

return R"rawliteral(
<!DOCTYPE html>
<html>

<head>

<meta charset="UTF-8">

<meta
 name="viewport"
 content="width=device-width,
 initial-scale=1,
 maximum-scale=1,
 user-scalable=no,
 viewport-fit=cover">

<meta
 name="apple-mobile-web-app-capable"
 content="yes">

<meta
 name="apple-mobile-web-app-status-bar-style"
 content="black-translucent">

<meta
 name="apple-mobile-web-app-title"
 content="Lanterns">

<meta
 name="theme-color"
 content="#081019">

<title>Lanterns</title>

<style>

* {
  box-sizing:border-box;
  -webkit-tap-highlight-color:transparent;
}

html {
  background:#081019;
}

body {

  margin:0;

  min-height:100vh;

  background:
    radial-gradient(
      circle at top,
      #183149 0%,
      #0c1824 38%,
      #081019 100%
    );

  color:white;

  font-family:
    -apple-system,
    BlinkMacSystemFont,
    "Segoe UI",
    Arial,
    sans-serif;

  padding-top:
    max(
      12px,
      env(safe-area-inset-top)
    );

  padding-left:14px;
  padding-right:14px;

  padding-bottom:
    max(
      25px,
      env(safe-area-inset-bottom)
    );
}

.app {

  max-width:520px;
  margin:auto;
}


/* ==============================================
   HEADER
   ============================================== */

.header {

  text-align:center;

  padding:
    10px 0 18px;
}

.lanternIcon {

  font-size:48px;

  filter:
    drop-shadow(
      0 0 14px
      rgba(255,180,40,.45)
    );
}

h1 {

  margin:
    3px 0 2px;

  font-size:29px;

  color:#ffd166;
}

.subtitle {

  color:#8194a8;
  font-size:13px;
}


/* ==============================================
   CARDS
   ============================================== */

.card {

  background:
    rgba(
      25,
      38,
      52,
      .94
    );

  border:
    1px solid
    rgba(
      255,
      255,
      255,
      .06
    );

  border-radius:22px;

  padding:18px;

  margin-bottom:15px;

  box-shadow:
    0 12px 30px
    rgba(0,0,0,.28);
}


/* ==============================================
   CONNECTION / POWER STATUS
   ============================================== */

.statusTop {

  display:flex;

  justify-content:
    space-between;

  align-items:center;

  font-size:13px;

  font-weight:700;
}

.online {
  color:#4ade80;
}

.offline {
  color:#ff6464;
}

.powerTextOn {
  color:#4ade80;
}

.powerTextOff {
  color:#ff8585;
}


/* ==============================================
   CURRENT THEME
   ============================================== */

.current {

  text-align:center;

  padding:
    21px 0 20px;
}

.themeIcon {

  font-size:39px;

  margin-bottom:5px;
}

.themeName {

  font-size:27px;

  font-weight:800;

  letter-spacing:
    -.5px;
}

.mode {

  color:#a8b7c6;

  margin-top:7px;

  font-size:15px;
}

.date {

  color:#718499;

  margin-top:5px;

  font-size:13px;
}


/* ==============================================
   BUTTONS
   ============================================== */

button {

  width:100%;

  border:0;

  border-radius:15px;

  padding:
    16px 7px;

  font-size:16px;

  font-weight:750;

  cursor:pointer;

  transition:
    transform .08s,
    opacity .08s,
    box-shadow .15s,
    outline .15s;

  touch-action:
    manipulation;
}

button:active {

  transform:
    scale(.96);

  opacity:.83;
}


/* ==============================================
   POWER
   ============================================== */

.power {

  display:grid;

  grid-template-columns:
    1fr 1fr;

  gap:11px;
}

.powerOn {

  background:#1e8f49;
  color:white;
}

.powerOff {

  background:#a93636;
  color:white;
}

.powerOn.active {

  background:#26d366;

  box-shadow:
    0 0 22px
    rgba(38,211,102,.55);

  outline:
    3px solid
    rgba(255,255,255,.9);
}

.powerOff.active {

  background:#ef4444;

  box-shadow:
    0 0 22px
    rgba(239,68,68,.5);

  outline:
    3px solid
    rgba(255,255,255,.9);
}


/* ==============================================
   AUTO HOLIDAY
   ============================================== */

.auto {

  background:#145cb8;
  color:white;

  margin-bottom:13px;
}

.auto.active {

  background:#2384ff;

  outline:
    3px solid white;

  box-shadow:
    0 0 24px
    rgba(35,132,255,.55);
}


/* ==============================================
   THEME GRID
   ============================================== */

.sectionTitle {

  color:#8fa3b7;

  font-size:12px;

  letter-spacing:1.4px;

  font-weight:800;

  text-align:center;

  margin:
    2px 0 13px;
}

.grid {

  display:grid;

  grid-template-columns:
    1fr 1fr;

  gap:10px;
}

.themeButton {

  position:relative;

  min-height:58px;

  outline:
    0 solid transparent;
}

.themeButton.active {

  outline:
    3px solid white;

  box-shadow:
    0 0 23px
    rgba(255,255,255,.32);

  transform:
    scale(1.015);
}

.themeButton.active::after {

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

  background:
    rgba(0,0,0,.42);

  color:white;

  font-size:13px;
}

.ice {
  background:#9de3ff;
  color:#102331;
}

.fire {
  background:#ffae17;
  color:#2b1800;
}

.halloween {

  background:
    linear-gradient(
      135deg,
      #ff7200,
      #a84cff
    );

  color:white;
}

.christmas {

  background:
    linear-gradient(
      135deg,
      #d83232,
      #24964b
    );

  color:white;
}

.patrick {

  background:#07873d;
  color:white;
}

.valentine {

  background:#ff477e;
  color:white;
}

.easter {

  background:
    linear-gradient(
      135deg,
      #c6a9ff,
      #ffadd5
    );

  color:#24133a;
}

.july {

  background:
    linear-gradient(
      135deg,
      #d63d3d,
      #f5f5f5 50%,
      #3376d8
    );

  color:#13294b;
}

.thanks {

  background:
    linear-gradient(
      135deg,
      #b86c20,
      #e6a535
    );

  color:#2b1704;
}


/* ==============================================
   BRIGHTNESS
   ============================================== */

.brightnessHeader {

  display:flex;

  justify-content:
    space-between;

  align-items:center;

  margin-bottom:15px;
}

.brightnessTitle {

  font-weight:800;

  font-size:17px;
}

#brightnessValue {

  color:#ffd166;

  font-size:19px;

  font-weight:800;
}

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

  background:
    linear-gradient(
      90deg,
      #41566c,
      #ffd166
    );
}

input[type=range]::-webkit-slider-thumb {

  -webkit-appearance:none;

  width:28px;
  height:28px;

  border-radius:50%;

  background:white;

  margin-top:-10px;

  box-shadow:
    0 2px 10px
    rgba(0,0,0,.5);
}


/* ==============================================
   FOOTER
   ============================================== */

.footer {

  text-align:center;

  color:#607286;

  font-size:11px;

  padding:
    5px 0 15px;
}

</style>

</head>


<body>

<div class="app">


<!-- ============================================
     HEADER
     ============================================ -->

<div class="header">

<div class="lanternIcon">
🏮
</div>

<h1>
Landscape Lanterns
</h1>

<div class="subtitle">
ESP32 Lighting Controller
</div>

</div>


<!-- ============================================
     STATUS CARD
     ============================================ -->

<div class="card">

<div class="statusTop">

<span
 id="connection"
 class="online">

● ONLINE

</span>

<span
 id="powerStatus"
 class="powerTextOff">

LIGHTS OFF

</span>

</div>


<div class="current">

<div
 id="themeIcon"
 class="themeIcon">

🔥

</div>

<div
 id="theme"
 class="themeName">

Loading...

</div>

<div
 id="mode"
 class="mode">

</div>

<div
 id="date"
 class="date">

</div>

</div>


<div class="power">

<button
 id="onButton"
 class="powerOn"
 onclick="setPower('on')">

ON

</button>

<button
 id="offButton"
 class="powerOff"
 onclick="setPower('off')">

OFF

</button>

</div>

</div>


<!-- ============================================
     THEMES
     ============================================ -->

<div class="card">

<div class="sectionTitle">
AUTOMATIC
</div>

<button
 id="autoButton"
 class="auto"
 onclick="setAuto()">

📅 AUTO HOLIDAY

</button>


<div class="sectionTitle">
MANUAL THEMES
</div>


<div class="grid">


<button
 id="theme0"
 class="themeButton ice"
 onclick="setTheme(0)">

❄️ Ice

</button>


<button
 id="theme1"
 class="themeButton fire"
 onclick="setTheme(1)">

🔥 Fire

</button>


<button
 id="theme2"
 class="themeButton halloween"
 onclick="setTheme(2)">

🎃 Halloween

</button>


<button
 id="theme3"
 class="themeButton christmas"
 onclick="setTheme(3)">

🎄 Christmas

</button>


<button
 id="theme4"
 class="themeButton patrick"
 onclick="setTheme(4)">

☘️ St. Patrick's

</button>


<button
 id="theme5"
 class="themeButton valentine"
 onclick="setTheme(5)">

💕 Valentine's

</button>


<button
 id="theme6"
 class="themeButton easter"
 onclick="setTheme(6)">

🐰 Easter

</button>


<button
 id="theme7"
 class="themeButton july"
 onclick="setTheme(7)">

🇺🇸 July 4th

</button>


<button
 id="theme8"
 class="themeButton thanks"
 onclick="setTheme(8)">

🦃 Thanksgiving

</button>


</div>

</div>


<!-- ============================================
     LANTERN COUNT
     ============================================ -->

<div class="card">

<div class="sectionTitle">
NUMBER OF LANTERNS
</div>

<div style="display:grid;grid-template-columns:1fr 1.2fr 1fr;gap:10px;align-items:center;">
<button class="auto" style="margin:0;" onclick="changeLanternCount(-1)">−</button>
<div id="lanternCount" style="text-align:center;font-size:30px;font-weight:800;color:#ffd166;">8</div>
<button class="auto" style="margin:0;" onclick="changeLanternCount(1)">+</button>
</div>

<button class="powerOn" style="margin-top:12px;" onclick="saveLanternCount()">
SAVE LANTERN COUNT
</button>

</div>


<!-- ============================================
     BRIGHTNESS
     ============================================ -->

<div class="card">

<div class="brightnessHeader">

<div class="brightnessTitle">
☀️ Brightness
</div>

<div id="brightnessValue">
--
</div>

</div>


<input
 id="brightness"
 type="range"
 min="20"
 max="255"
 value="200">

</div>


<div class="footer">

🏮 lanterns.local:8080

</div>

</div>


<script>

// ====================================================
// GLOBALS
// ====================================================

let brightnessTimer;

let userMovingSlider = false;

let pendingLanternCount = 8;


// ====================================================
// THEME ICONS
// ====================================================

const themeIcons = [

  '❄️',
  '🔥',
  '🎃',
  '🎄',
  '☘️',
  '💕',
  '🐰',
  '🇺🇸',
  '🦃'

];


// ====================================================
// UPDATE SCREEN
// ====================================================

function updateScreen(data) {

  // --------------------------------
  // ONLINE
  // --------------------------------

  const connection =
    document.getElementById(
      'connection'
    );

  connection.className =
    'online';

  connection.innerText =
    '● ONLINE';


  // --------------------------------
  // POWER
  // --------------------------------

  const powerStatus =
    document.getElementById(
      'powerStatus'
    );

  const onButton =
    document.getElementById(
      'onButton'
    );

  const offButton =
    document.getElementById(
      'offButton'
    );


  if (data.power) {

    powerStatus.innerText =
      'LIGHTS ON';

    powerStatus.className =
      'powerTextOn';

    onButton.classList.add(
      'active'
    );

    offButton.classList.remove(
      'active'
    );

  } else {

    powerStatus.innerText =
      'LIGHTS OFF';

    powerStatus.className =
      'powerTextOff';

    offButton.classList.add(
      'active'
    );

    onButton.classList.remove(
      'active'
    );
  }


  // --------------------------------
  // CURRENT THEME
  // --------------------------------

  document.getElementById(
    'theme'
  ).innerText =
    data.theme;


  document.getElementById(
    'themeIcon'
  ).innerText =
    themeIcons[
      data.themeId
    ] || '🏮';


  // --------------------------------
  // MODE
  // --------------------------------

  document.getElementById(
    'mode'
  ).innerText =
    data.auto
      ? '📅 Auto Holiday'
      : '🎛️ Manual Mode';


  document.getElementById(
    'date'
  ).innerText =
    data.date;


  // --------------------------------
  // AUTO BUTTON
  // --------------------------------

  const autoButton =
    document.getElementById(
      'autoButton'
    );


  if (data.auto) {

    autoButton.classList.add(
      'active'
    );

  } else {

    autoButton.classList.remove(
      'active'
    );
  }


  // --------------------------------
  // THEME BUTTONS
  // --------------------------------

  for (
    let i = 0;
    i <= 8;
    i++
  ) {

    const button =
      document.getElementById(
        'theme' + i
      );

    button.classList.remove(
      'active'
    );
  }


  // Highlight manual theme only
  // when Auto Holiday is OFF.

  if (!data.auto) {

    const activeTheme =
      document.getElementById(
        'theme' +
        data.themeId
      );

    if (activeTheme) {

      activeTheme.classList.add(
        'active'
      );
    }
  }


  // --------------------------------
  // LANTERN COUNT
  // --------------------------------

  if (typeof data.lanternCount !== 'undefined') {
    pendingLanternCount = data.lanternCount;
    document.getElementById('lanternCount').innerText = pendingLanternCount;
  }


  // --------------------------------
  // BRIGHTNESS
  // --------------------------------

  const slider =
    document.getElementById(
      'brightness'
    );


  if (!userMovingSlider) {

    slider.value =
      data.brightness;

    showBrightness(
      data.brightness
    );
  }
}


// ====================================================
// LOAD STATUS
// ====================================================

async function loadStatus() {

  try {

    const response =
      await fetch(
        '/api/status',
        {
          cache:'no-store'
        }
      );


    if (!response.ok) {

      throw new Error(
        'Controller unavailable'
      );
    }


    const data =
      await response.json();


    updateScreen(data);

  }

  catch(error) {

    const connection =
      document.getElementById(
        'connection'
      );

    connection.className =
      'offline';

    connection.innerText =
      '● OFFLINE';
  }
}


// ====================================================
// POWER
// ====================================================

async function setPower(state) {

  // Immediate visual feedback

  if (state === 'on') {

    document
      .getElementById(
        'onButton'
      )
      .classList
      .add('active');

    document
      .getElementById(
        'offButton'
      )
      .classList
      .remove('active');

  } else {

    document
      .getElementById(
        'offButton'
      )
      .classList
      .add('active');

    document
      .getElementById(
        'onButton'
      )
      .classList
      .remove('active');
  }


  try {

    await fetch(
      '/api/power?state=' +
      encodeURIComponent(
        state
      )
    );

    setTimeout(
      loadStatus,
      100
    );

  }

  catch(error) {

    loadStatus();
  }
}


// ====================================================
// MANUAL THEME
// ====================================================

async function setTheme(id) {

  // Give immediate button feedback

  document
    .getElementById(
      'autoButton'
    )
    .classList
    .remove('active');


  for (
    let i = 0;
    i <= 8;
    i++
  ) {

    document
      .getElementById(
        'theme' + i
      )
      .classList
      .remove('active');
  }


  document
    .getElementById(
      'theme' + id
    )
    .classList
    .add('active');


  try {

    await fetch(
      '/api/theme?id=' +
      id
    );

    setTimeout(
      loadStatus,
      100
    );

  }

  catch(error) {

    loadStatus();
  }
}


// ====================================================
// AUTO HOLIDAY
// ====================================================

async function setAuto() {

  document
    .getElementById(
      'autoButton'
    )
    .classList
    .add('active');


  for (
    let i = 0;
    i <= 8;
    i++
  ) {

    document
      .getElementById(
        'theme' + i
      )
      .classList
      .remove('active');
  }


  try {

    await fetch(
      '/api/auto'
    );

    setTimeout(
      loadStatus,
      100
    );

  }

  catch(error) {

    loadStatus();
  }
}


// ====================================================
// BRIGHTNESS
// ====================================================

function showBrightness(value) {

  const percent =
    Math.round(
      value /
      255 *
      100
    );


  document.getElementById(
    'brightnessValue'
  ).innerText =
    percent + '%';
}


const slider =
  document.getElementById(
    'brightness'
  );


slider.addEventListener(
  'touchstart',
  function() {

    userMovingSlider = true;
  }
);


slider.addEventListener(
  'mousedown',
  function() {

    userMovingSlider = true;
  }
);


slider.addEventListener(
  'input',
  function() {

    userMovingSlider = true;

    const value =
      this.value;

    showBrightness(value);

    clearTimeout(
      brightnessTimer
    );


    brightnessTimer =
      setTimeout(
        async function() {

          try {

            await fetch(
              '/api/brightness?value=' +
              value
            );

          }

          catch(error) {
          }

        },
        100
      );
  }
);


slider.addEventListener(
  'touchend',
  function() {

    userMovingSlider = false;

    setTimeout(
      loadStatus,
      200
    );
  }
);


slider.addEventListener(
  'mouseup',
  function() {

    userMovingSlider = false;

    setTimeout(
      loadStatus,
      200
    );
  }
);


// ====================================================
// START APP
// ====================================================

loadStatus();

setInterval(
  loadStatus,
  3000
);


function changeLanternCount(amount) {
  pendingLanternCount += amount;
  if (pendingLanternCount < 1) pendingLanternCount = 1;
  if (pendingLanternCount > 50) pendingLanternCount = 50;
  document.getElementById('lanternCount').innerText = pendingLanternCount;
}

async function saveLanternCount() {
  try {
    await fetch('/api/lanterns?value=' + pendingLanternCount, { cache:'no-store' });
    await loadStatus();
  } catch (error) {
    console.log(error);
  }
}

</script>

</body>

</html>
)rawliteral";
}

// =====================================================
// WEB ROOT
// =====================================================

void handleRoot() {

  server.send(
    200,
    "text/html; charset=utf-8",
    buildWebPage()
  );
}

// =====================================================
// ORIGINAL MANUAL THEME ROUTE
// Kept for compatibility.
// =====================================================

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
    }
  }

  server.sendHeader(
    "Location",
    "/"
  );

  server.send(303);
}

// =====================================================
// ORIGINAL AUTO ROUTE
// =====================================================

void handleAuto() {

  autoHoliday = true;

  currentTheme =
    determineHolidayTheme();

  initializeFire();
  initializeIce();

  saveSettings();

  server.sendHeader(
    "Location",
    "/"
  );

  server.send(303);
}

// =====================================================
// ORIGINAL BRIGHTNESS ROUTE
// =====================================================

void handleBrightness() {

  if (
    server.hasArg("value")
  ) {

    masterBrightness =
      constrain(
        server
          .arg("value")
          .toInt(),
        20,
        255
      );

    saveSettings();
  }

  server.sendHeader(
    "Location",
    "/"
  );

  server.send(303);
}

// =====================================================
// WEB SERVER
// =====================================================

void setupWebServer() {

  // Main iPhone interface
  server.on(
    "/",
    handleRoot
  );

  // New instant-control API
  server.on(
    "/api/status",
    handleStatus
  );

  server.on(
    "/api/power",
    apiPower
  );

  server.on(
    "/api/theme",
    apiTheme
  );

  server.on(
    "/api/auto",
    apiAuto
  );

  server.on(
    "/api/brightness",
    apiBrightness
  );

  server.on("/api/lanterns", apiLanternCount);

  // Old routes kept for compatibility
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
    "Web app started on port 8080."
  );
}

// =====================================================
// SETUP
// =====================================================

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

  wifiWasConnected =
    (WiFi.status() == WL_CONNECTED);

  setupTime();

  // Pick today's holiday theme
  // if Auto Holiday was saved ON.
  if (autoHoliday) {

    currentTheme =
      determineHolidayTheme();

    saveSettings();
  }

  // Restore the user's last requested power state after a watchdog
  // reboot or ordinary power cycle.
  if (savedPowerState) {
    Serial.println("POWER: restoring ON state after reboot.");
    turnOn();
  } else {
    Serial.println("POWER: restored OFF state.");
  }

  setupWebServer();

  // ==================================================
  // ALEXA
  // Keep fauxmoESP on port 80.
  // ==================================================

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
    " LANDSCAPE LANTERN CONTROLLER"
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

  Serial.println();

  Serial.println(
    "iPhone/Web:"
  );

  Serial.println(
    "http://lanterns.local:8080"
  );

  Serial.println();

  Serial.println(
    "Alexa device:"
  );

  Serial.println(
    ALEXA_DEVICE
  );

  Serial.println(
    "================================"
  );
}

// =====================================================
// MAIN LOOP
// =====================================================

void loop() {

  // Keep WiFi alive and recover automatically if the router drops us.
  checkWiFiConnection();

  // Detect the harder failure where WiFi.status() still says connected
  // but the network stack has stopped passing real traffic.
  checkNetworkHealth();

  // Alexa
  fauxmo.handle();

  // iPhone / web interface
  server.handleClient();

  // LED animations
  updateLanterns();

  // Check calendar once per minute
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
