
#include "SoftwareSerial.h"
#include <Adafruit_NeoPixel.h>

#ifdef __AVR__
#include <avr/power.h>
#endif

// set number of pixels in strip
int numPix = 10;
// set pin to control neopixels
int neoPin = 3;
// set initial brightness 0-255
int brightness = 255;

// create led object
Adafruit_NeoPixel ledStrip = Adafruit_NeoPixel(numPix, neoPin, NEO_GRBW + NEO_KHZ800);

void setup() {
  // initialize neopixels
  ledStrip.begin();
  ledStrip.setBrightness(brightness);
  ledStrip.show();
}

  

void loop() {
  int volMin = 15;
  int volMax = 31;
  int randomVol = random(volMin, volMax);
  // lightning variables
  // use rgbw neopixel adjust the following values to tweak lightning base color
  int r = random(40, 80);
  int g = random(10, 25);
  int b = random(0, 10);
  
  uint32_t color = ledStrip.Color(r, g, b, 50);
  // number of flashes
  int flashCount = random (5, 15);
  // flash white brightness range - 0-255
  int flashBrightnessMin =  10;
  int flashBrightnessMax =  255;
  // flash duration range - ms
  int flashDurationMin = 5;
  int flashDurationMax = 75;
  // flash off range - ms
  int flashOffsetMin = 0;
  int flashOffsetMax = 75;
  // time to next flash range - ms
  int nextFlashDelayMin = 1;
  int nextFlashDelayMax = 50;
  // map white value to volume - louder is brighter
  int flashBrightness = map(randomVol, volMin, volMax, flashBrightnessMin, flashBrightnessMax);

  // map flash to thunder delay - invert mapping
  int thunderDelay = map(randomVol,  volMin, volMax, 1000, 250);

  // randomize pause between strikes
  // longests track length - ms
  int longestTrack = 18000;
  // intensity - closer to longestTrack is more intense
  int stormIntensity = 30000;
  long strikeDelay = random(longestTrack, stormIntensity);

  

  for (int flash = 0 ; flash <= flashCount; flash += 1) {
    // add variety to color
    int colorV = random(0, 50);
    if (colorV < 0) colorV = 0;
    // flash segments of neopixel strip
    color = ledStrip.Color(r + colorV, g + colorV, b + colorV, flashBrightness);
    ledStrip.fill(color, 0, 4);
    ledStrip.show();
    delay(random(flashOffsetMin, flashOffsetMax));
    ledStrip.fill(color, 8, 4);
    ledStrip.show();
    delay(random(flashOffsetMin, flashOffsetMax));
    ledStrip.fill(color, 4, 4);
    ledStrip.show();
    delay(random(flashOffsetMin, flashOffsetMax));
    ledStrip.fill(color, 9, 14);
    ledStrip.show();
    delay (random(flashDurationMin, flashDurationMax));
    ledStrip.clear();
    ledStrip.show();
    delay (random(nextFlashDelayMin, nextFlashDelayMax));
  }
  // pause between flash and thunder
  //delay (thunderDelay);

  delay(strikeDelay);
 
}
