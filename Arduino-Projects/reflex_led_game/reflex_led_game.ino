#include <Adafruit_NeoPixel.h>

#define LED_PIN    6     // Data pin for LED column
#define NUM_LEDS   5    // Number of LEDs in the column
#define BUTTON_PIN 2     // Push button pin
#define BUZZER_PIN 3     // Piezo buzzer pin

Adafruit_NeoPixel strip(NUM_LEDS, LED_PIN, NEO_GRB + NEO_KHZ800);

bool gameActive = false;
int currentLED = 0; 
unsigned long lastMoveTime = 0;
unsigned long moveInterval = 200;   // starting speed (ms between moves)
unsigned long minInterval = 60;     // fastest speed allowed

void setup() {
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(BUZZER_PIN, OUTPUT);
  strip.begin();
  strip.show();
  randomSeed(analogRead(A0));

  startSound();
  delay(500);
}

void loop() {
  if (!gameActive) {
    startRound();
  }

  if (gameActive && millis() - lastMoveTime > moveInterval) {
    moveLightDown();
    lastMoveTime = millis();
  }

  // Check button press
  if (digitalRead(BUTTON_PIN) == LOW && gameActive) {
    checkWin();
    delay(300); // debounce
    gameActive = false;
  }
}

void startRound() {
  strip.clear();
  currentLED = 0; // start at top
  strip.setPixelColor(currentLED, strip.Color(0, 0, 255));
  strip.show();

  tickSound();
  
  lastMoveTime = millis();
  gameActive = true;
}

void moveLightDown() {
  strip.clear();
  currentLED++;
  
  if (currentLED >= NUM_LEDS) {
    // Reached bottom without press = lose
    loseEffect();
    gameActive = false;
    return;
  }

  strip.setPixelColor(currentLED, strip.Color(0, 0, 255));
  strip.show();

  tickSound();
}

void checkWin() {
  if (currentLED == 0) {
    winEffect();

    // speed up for next round
    if (moveInterval > minInterval) {
      moveInterval -= 20;  // increase difficulty
    }
  } else {
    loseEffect();
  }
}

// ---------------- Sound Effects ----------------
void startSound() {
  // game start melody
  tone(BUZZER_PIN, 600, 150); delay(200);
  tone(BUZZER_PIN, 800, 150); delay(200);
  tone(BUZZER_PIN, 1000, 150); delay(200);
}

void tickSound() {
  tone(BUZZER_PIN, 900, 50); // short tick
}

void winEffect() {
  // win melody
  tone(BUZZER_PIN, 1000, 150); delay(180);
  tone(BUZZER_PIN, 1300, 150); delay(180);
  tone(BUZZER_PIN, 1600, 200);

  // flash all LEDs green
  for (int i = 0; i < 3; i++) {
    strip.fill(strip.Color(0, 255, 0));
    strip.show();
    delay(200);
    strip.clear();
    strip.show();
    delay(200);
  }
}

void loseEffect() {
  // reset speed
  moveInterval = 200;

  // descending sad tones
  tone(BUZZER_PIN, 600, 200); delay(250);
  tone(BUZZER_PIN, 400, 200); delay(250);
  tone(BUZZER_PIN, 200, 400);

  // falling LED animation w/ drop sound
  for (int i = 0; i < NUM_LEDS; i++) {
    strip.clear();
    strip.setPixelColor(i, strip.Color(255, 0, 0));
    strip.show();
    tone(BUZZER_PIN, 300 - (i * 10), 60); 
    delay(80);
  }
}

