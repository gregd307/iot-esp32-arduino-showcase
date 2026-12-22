#include <FastLED.h>
#define NUM_LEDS 144
#define DATA_PIN 3
int g_Brightness = 255;
CRGB leds[NUM_LEDS];

static const CRGB colors[] =
{
  CRGB::Green,
  CRGB::Red,
  CRGB::Blue,
  CRGB::Orange,
  CRGB::Yellow,
  CRGB::Purple
};


#include <SoftwareSerial.h>
#include "Adafruit_Soundboard.h"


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
  pinMode(act, INPUT_PULLUP);

  FastLED.addLeds<NEOPIXEL, DATA_PIN>(leds, NUM_LEDS);
  FastLED.setBrightness(g_Brightness);
  

 pinMode(act, INPUT_PULLUP);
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
  
   
}

void loop() {
  

  FastLED.clear();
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

  
  sfx.playTrack("INOUT   OGG");
  Serial.println("starting led");
  int playing = digitalRead(act);
  for (int x= NUM_LEDS; x > 0; x = x - 3) {
      int pickedIndex = random(colors);
      CRGB color = colors[pickedIndex];
      for (int f=0; f < x; f = f + 3) {
        if (f > 0){
          leds[f - 1] = CRGB::Black; FastLED.show(); 
          leds[f - 2] = CRGB::Black; FastLED.show(); 
          leds[f - 3] = CRGB::Black; FastLED.show(); delay(500);
        }
        
        leds[f] = color; FastLED.show(); 
        leds[f + 1] = color; FastLED.show(); 
        leds[f + 2] = color; FastLED.show(); delay(500);
      
      }
  }
  
  
  

 
}





  

