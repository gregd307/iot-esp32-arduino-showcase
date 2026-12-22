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
  NEO_GRB + NEO_KHZ800
);

// ----------------------------------------------------
// ALEXA
// ----------------------------------------------------

fauxmoESP fauxmo;

#define ALEXA_DEVICE "Landscape Lanterns"

// ----------------------------------------------------
// STATE
// ----------------------------------------------------

bool lanternsOn = false;

unsigned long lastFireUpdate = 0;

// Individual brightness values for each lantern
int currentBrightness[LED_COUNT];
int targetBrightness[LED_COUNT];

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
// CREATE A FIRE COLOR
// ----------------------------------------------------

uint32_t fireColor(int brightness) {

  brightness = constrain(brightness, 0, 255);

  // Warm flame base
  int red   = brightness;
  int green = brightness * 0.32;
  int blue  = brightness * 0.015;

  // Occasional yellow flare
  if (random(100) < 8) {
    green = brightness * 0.55;
  }

  // Occasional deeper orange/red
  if (random(100) < 10) {
    green *= 0.65;
  }

  red   = constrain(red,   0, 255);
  green = constrain(green, 0, 255);
  blue  = constrain(blue,  0, 255);

  return lanterns.Color(red, green, blue);
}

// ----------------------------------------------------
// UPDATE FIRE EFFECT
// ----------------------------------------------------

void updateFire() {

  if (!lanternsOn) {
    return;
  }

  // About 30 updates per second
  if (millis() - lastFireUpdate < 35) {
    return;
  }

  lastFireUpdate = millis();

  for (int i = 0; i < LED_COUNT; i++) {

    // Occasionally choose a new target brightness
    if (random(100) < 18) {

      targetBrightness[i] = random(90, 230);

      // Rare bright flame flare
      if (random(100) < 7) {
        targetBrightness[i] = random(220, 256);
      }

      // Rare darker dip
      if (random(100) < 8) {
        targetBrightness[i] = random(55, 100);
      }
    }

    // Smoothly move toward target brightness
    if (currentBrightness[i] < targetBrightness[i]) {
      currentBrightness[i] += random(1, 6);
    }

    if (currentBrightness[i] > targetBrightness[i]) {
      currentBrightness[i] -= random(1, 6);
    }

    currentBrightness[i] =
      constrain(currentBrightness[i], 30, 255);

    lanterns.setPixelColor(
      i,
      fireColor(currentBrightness[i])
    );
  }

  lanterns.show();
}

// ----------------------------------------------------
// TURN LANTERNS ON
// ----------------------------------------------------

void turnLanternsOn() {

  lanternsOn = true;

  for (int i = 0; i < LED_COUNT; i++) {

    currentBrightness[i] = random(100, 180);
    targetBrightness[i]  = random(100, 220);
  }

  Serial.println("Lanterns ON");
}

// ----------------------------------------------------
// TURN LANTERNS OFF
// ----------------------------------------------------

void turnLanternsOff() {

  lanternsOn = false;

  lanterns.clear();
  lanterns.show();

  Serial.println("Lanterns OFF");
}

// ----------------------------------------------------
// SETUP
// ----------------------------------------------------

void setup() {

  Serial.begin(115200);

  randomSeed(esp_random());

  lanterns.begin();
  lanterns.clear();
  lanterns.show();

  // Initialize independent lantern flames
  for (int i = 0; i < LED_COUNT; i++) {
    currentBrightness[i] = random(100, 180);
    targetBrightness[i]  = random(100, 220);
  }

  connectWiFi();

  // Alexa / Fauxmo configuration
  fauxmo.createServer(true);

  // Required for newer Alexa generations
  fauxmo.setPort(80);

  fauxmo.enable(true);

  fauxmo.addDevice(ALEXA_DEVICE);

  fauxmo.onSetState(
    [](unsigned char device_id,
       const char * device_name,
       bool state,
       unsigned char value) {

      Serial.print("Alexa command: ");
      Serial.print(device_name);

      if (state) {
        Serial.println(" ON");
        turnLanternsOn();
      } else {
        Serial.println(" OFF");
        turnLanternsOff();
      }
    }
  );

  Serial.println();
  Serial.println("Ready.");
  Serial.println("Ask Alexa to discover devices.");
}

// ----------------------------------------------------
// MAIN LOOP
// ----------------------------------------------------

void loop() {

  fauxmo.handle();

  updateFire();
}
