


#include <SoftwareSerial.h>
#include "Adafruit_Soundboard.h"
#include <Adafruit_NeoPixel.h>

#ifdef __AVR__
#include <avr/power.h>
#endif

// set number of pixels in strip
int numPix = 144;
// set pin to control neopixels
int neoPin = 3;
// set initial brightness 0-255
int brightness = 150;

// create led object
Adafruit_NeoPixel ledStrip = Adafruit_NeoPixel(numPix, neoPin, NEO_GRBW + NEO_KHZ800);


// Choose any two pins that can be used with SoftwareSerial to RX & TX
#define SFX_TX 10
#define SFX_RX 11

// Connect to the RST pin on the Sound Board
#define SFX_RST 4

// You can also monitor the ACT pin for when audio is playing!

// we'll be using software serial
SoftwareSerial ss = SoftwareSerial(SFX_TX, SFX_RX);

// pass the software serial to Adafruit_soundboard, the second
// argument is the debug port (not used really) and the third 
// arg is the reset pin
Adafruit_Soundboard sfx = Adafruit_Soundboard(&ss, NULL, SFX_RST);
// can also try hardware serial with
// Adafruit_Soundboard sfx = Adafruit_Soundboard(&Serial1, NULL, SFX_RST);

const int act = 5;

  
    
void setup() {
  Serial.begin(115200);
  Serial.println("Adafruit Sound Board!");
  
  // softwareserial at 9600 baud
  ss.begin(9600);
  // can also do Serial1.begin(9600)

  if (!sfx.reset()) {
    Serial.println("Not found");
    while (1);
  }
  Serial.println("SFX board found");
  // initialize neopixels
  ledStrip.begin();
  ledStrip.setBrightness(brightness);
  ledStrip.show();
  
  pinMode(act, INPUT_PULLUP);
  
}

void loop() {

  
  uint8_t files = sfx.listFiles();
  Serial.println("File Listing");
  Serial.println("========================");
  Serial.println();
  Serial.print("Found "); Serial.print(files); Serial.println(" Files");
  for (uint8_t f=0; f<files; f++) {
    Serial.print(f); 
    Serial.print("\tname: "); Serial.print(sfx.fileName(f));
    Serial.print("\tsize: "); Serial.println(sfx.fileSize(f));
  }
  Serial.println("========================");

  
  sfx.playTrack("MAD     OGG");
  Serial.println("starting led");
  
  thunder();
  

 
}

  void thunder(){
    
      int playing = 0;
      playing = digitalRead(act);
      Serial.println(playing);
      do {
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
         delay (thunderDelay);

         delay(strikeDelay);
        playing = digitalRead(act);
        Serial.println(playing);
        Serial.println("is playing");
      } while (playing == 0);


  }


  

