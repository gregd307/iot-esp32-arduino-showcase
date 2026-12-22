#include <FastLED.h>
#define NUM_LEDS 18
#define DATA_PIN 3
int g_Brightness = 10;
CRGB leds[NUM_LEDS];

static const CRGB colors[] =
{
  CRGB::Green,
  CRGB::Red,
  CRGB::Blue,
  CRGB::Orange,
  CRGB::Indigo,
  CRGB::Cyan
};

void setup() { FastLED.addLeds<NEOPIXEL, DATA_PIN>(leds, NUM_LEDS); }
void loop() {
  FastLED.setBrightness(g_Brightness);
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