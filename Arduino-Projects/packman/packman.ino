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
  
  
  
  const int k = 38;
  const int o = 40;
  const int n = 42;
  const int g = 44;
  const int donkey = 46;
  const int kong = 48;
  const int zelda = 50;
  const int frogger = 52;
  const int act = 5;

  
  byte lights[] = { 38,40,42,44,46,48,50,52} ;

  byte lightCount = sizeof(lights) / sizeof(lights[0]);


  
void setup() {
  pinMode(k, OUTPUT); //make sure you have set your pins as inputs or outputs
  pinMode(o, OUTPUT); //make sure you have set your pins as inputs or outputs
  pinMode(n, OUTPUT); //make sure you have set your pins as inputs or outputs
  pinMode(g, OUTPUT); //make sure you have set your pins as inputs or outputs
  pinMode(donkey, OUTPUT); //make sure you have set your pins as inputs or outputs
  pinMode(kong, OUTPUT); //make sure you have set your pins as inputs or outputs
  pinMode(zelda, OUTPUT); //make sure you have set your pins as inputs or outputs
  pinMode(frogger, OUTPUT); //make sure you have set your pins as inputs or outputs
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

  digitalWrite(k, LOW);
  digitalWrite(o, LOW);
  digitalWrite(n, LOW);
  digitalWrite(g, LOW);
  digitalWrite(donkey, LOW);
  digitalWrite(kong, LOW);
  digitalWrite(zelda, LOW);
  digitalWrite(frogger, LOW);

  
  sfx.playTrack("KONG2   OGG");
  flash();
  sfx.playTrack("KONG    OGG");
  flash();
 
  
 
 
}



void flash() {
  int playing = 0;
  playing = digitalRead(act);
  Serial.println(playing);
  do {
      digitalWrite(k, HIGH);
      digitalWrite(o, HIGH);
      digitalWrite(n, HIGH);
      digitalWrite(g, HIGH);
      digitalWrite(donkey, HIGH);

      

      playing = digitalRead(act);
      Serial.println(playing);
      Serial.println("is playing");
    } while (playing == 0);
  digitalWrite(light, LOW);

}
