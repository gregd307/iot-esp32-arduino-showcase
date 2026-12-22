#include <WiFi.h>
#include <Adafruit_NeoPixel.h>
#include <fauxmoESP.h>

// ----------------------------------------------------
// WIFI
// ----------------------------------------------------

#define WIFI_SSID     "YOUR_WIFI_SSID"
#define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"

// ----------------------------------------------------
// LED SETUP
// ----------------------------------------------------

#define LED_PIN   5
#define LED_COUNT 8

Adafruit_NeoPixel lanterns(
  LED_COUNT,
  LED_PIN,
  NEO_RGB + NEO_KHZ800
);

// ----------------------------------------------------
// ALEXA
// ----------------------------------------------------

fauxmoESP fauxmo;

#define ALEXA_DEVICE "Landscape Lanterns"

// ----------------------------------------------------
// EFFECT STATE
// ----------------------------------------------------

enum LanternState {
  STATE_OFF,
  STATE_IGNITING,
  STATE_BURNING,
  STATE_FADING
};

LanternState lanternState = STATE_OFF;

// ----------------------------------------------------
// FIRE DATA
// ----------------------------------------------------

int currentBrightness[LED_COUNT];
int targetBrightness[LED_COUNT];

float flameWarmth[LED_COUNT];

unsigned long lastFireUpdate = 0;
unsigned long stateStartTime = 0;

// ----------------------------------------------------
// TIMING
// ----------------------------------------------------

const unsigned long FIRE_UPDATE_MS = 35;
const unsigned long IGNITION_TIME  = 1800;
const unsigned long FADE_TIME      = 2200;

// ----------------------------------------------------
// WIFI CONNECTION
// ----------------------------------------------------

void connectWiFi() {

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("Connecting to WiFi");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("WiFi connected!");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
}

// ----------------------------------------------------
// FIRE COLOR
// ----------------------------------------------------

uint32_t fireColor(int brightness, float warmth) {

  brightness = constrain(brightness, 0, 255);

  // warmth normally around 0.25 - 0.55
  int red = brightness;

  int green =
    brightness * warmth;

  int blue =
    brightness * 0.008;

  red   = constrain(red,   0, 255);
  green = constrain(green, 0, 255);
  blue  = constrain(blue,  0, 255);

  return lanterns.Color(red, green, blue);
}

// ----------------------------------------------------
// INITIALIZE FLAMES
// ----------------------------------------------------

void initializeFlames() {

  for (int i = 0; i < LED_COUNT; i++) {

    currentBrightness[i] = random(50, 90);

    targetBrightness[i] =
      random(120, 200);

    flameWarmth[i] =
      random(28, 44) / 100.0;
  }
}

// ----------------------------------------------------
// NORMAL FIRE EFFECT
// ----------------------------------------------------

void updateBurningFire() {

  for (int i = 0; i < LED_COUNT; i++) {

    // Pick a new target occasionally
    if (random(100) < 13) {

      targetBrightness[i] =
        random(110, 215);

      // Bright yellow flare
      if (random(100) < 7) {
        targetBrightness[i] =
          random(220, 256);

        flameWarmth[i] =
          random(45, 58) / 100.0;
      }

      // Dark ember dip
      else if (random(100) < 10) {
        targetBrightness[i] =
          random(60, 110);

        flameWarmth[i] =
          random(22, 32) / 100.0;
      }

      // Normal flame
      else {
        flameWarmth[i] =
          random(28, 43) / 100.0;
      }
    }

    // Smooth brightness movement
    if (currentBrightness[i] < targetBrightness[i]) {

      currentBrightness[i] +=
        random(1, 5);

      if (currentBrightness[i] >
          targetBrightness[i]) {

        currentBrightness[i] =
          targetBrightness[i];
      }
    }

    else if (currentBrightness[i] >
             targetBrightness[i]) {

      currentBrightness[i] -=
        random(1, 4);

      if (currentBrightness[i] <
          targetBrightness[i]) {

        currentBrightness[i] =
          targetBrightness[i];
      }
    }

    currentBrightness[i] =
      constrain(currentBrightness[i], 45, 255);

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

// ----------------------------------------------------
// IGNITION EFFECT
// ----------------------------------------------------

void updateIgnition() {

  unsigned long elapsed =
    millis() - stateStartTime;

  float progress =
    (float)elapsed / IGNITION_TIME;

  if (progress >= 1.0) {

    progress = 1.0;

    lanternState =
      STATE_BURNING;

    Serial.println("Ignition complete");
  }

  for (int i = 0; i < LED_COUNT; i++) {

    // Slightly stagger each lantern
    float delayFactor =
      i * 0.045;

    float localProgress =
      progress - delayFactor;

    if (localProgress < 0) {
      localProgress = 0;
    }

    if (localProgress > 1) {
      localProgress = 1;
    }

    // Irregular startup brightness
    int flicker =
      random(-12, 13);

    int brightness =
      (int)(localProgress * 170)
      + flicker;

    brightness =
      constrain(brightness, 0, 190);

    float warmth =
      random(30, 48) / 100.0;

    lanterns.setPixelColor(
      i,
      fireColor(
        brightness,
        warmth
      )
    );
  }

  lanterns.show();
}

// ----------------------------------------------------
// FADE OUT
// ----------------------------------------------------

void updateFadeOut() {

  unsigned long elapsed =
    millis() - stateStartTime;

  float progress =
    (float)elapsed / FADE_TIME;

  if (progress >= 1.0) {

    lanterns.clear();
    lanterns.show();

    lanternState =
      STATE_OFF;

    Serial.println("Lanterns OFF");

    return;
  }

  float remaining =
    1.0 - progress;

  for (int i = 0; i < LED_COUNT; i++) {

    int brightness =
      currentBrightness[i]
      * remaining;

    // Tiny dying-ember irregularity
    brightness +=
      random(-5, 5);

    brightness =
      constrain(
        brightness,
        0,
        255
      );

    float warmth =
      0.20 +
      (0.15 * remaining);

    lanterns.setPixelColor(
      i,
      fireColor(
        brightness,
        warmth
      )
    );
  }

  lanterns.show();
}

// ----------------------------------------------------
// MASTER EFFECT UPDATE
// ----------------------------------------------------

void updateLanterns() {

  if (lanternState == STATE_OFF) {
    return;
  }

  if (millis() - lastFireUpdate <
      FIRE_UPDATE_MS) {
    return;
  }

  lastFireUpdate = millis();

  switch (lanternState) {

    case STATE_IGNITING:
      updateIgnition();
      break;

    case STATE_BURNING:
      updateBurningFire();
      break;

    case STATE_FADING:
      updateFadeOut();
      break;

    default:
      break;
  }
}

// ----------------------------------------------------
// TURN ON
// ----------------------------------------------------

void turnLanternsOn() {

  initializeFlames();

  lanternState =
    STATE_IGNITING;

  stateStartTime =
    millis();

  Serial.println(
    "Lanterns igniting..."
  );
}

// ----------------------------------------------------
// TURN OFF
// ----------------------------------------------------

void turnLanternsOff() {

  if (lanternState ==
      STATE_OFF) {

    return;
  }

  lanternState =
    STATE_FADING;

  stateStartTime =
    millis();

  Serial.println(
    "Lanterns fading out..."
  );
}

// ----------------------------------------------------
// SETUP
// ----------------------------------------------------

void setup() {

  Serial.begin(115200);

  randomSeed(
    esp_random()
  );

  lanterns.begin();

  lanterns.clear();

  lanterns.show();

  initializeFlames();

  connectWiFi();

  // Alexa / Fauxmo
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

        Serial.println(
          " ON"
        );

        turnLanternsOn();

      } else {

        Serial.println(
          " OFF"
        );

        turnLanternsOff();
      }
    }
  );

  Serial.println();

  Serial.println(
    "Ready."
  );

  Serial.println(
    "Ask Alexa to discover devices."
  );
}

// ----------------------------------------------------
// MAIN LOOP
// ----------------------------------------------------

void loop() {

  fauxmo.handle();

  updateLanterns();
}