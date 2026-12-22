#include <IRremote.hpp>

const int IR_PIN = 2;
const int LED_PIN = 13;

int health = 5;

unsigned long lastHitTime = 0;
const unsigned long HIT_COOLDOWN = 350;

bool isLaserTagHit(unsigned long raw) {
  switch (raw) {
    case 0x4007D:
    case 0x2047D:
    case 0x2447B:
    case 0x6407B:
    case 0x2007B:
    case 0x6427B:
      return true;

    default:
      return false;
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(LED_PIN, OUTPUT);

  IrReceiver.begin(IR_PIN, ENABLE_LED_FEEDBACK);

  Serial.println("Laser tag target armed");
  Serial.println("Health = 5");
}

void loop() {
  if (IrReceiver.decode()) {
    unsigned long raw = IrReceiver.decodedIRData.decodedRawData;

    Serial.print("Raw: 0x");
    Serial.println(raw, HEX);

    if (isLaserTagHit(raw) && millis() - lastHitTime > HIT_COOLDOWN) {
      lastHitTime = millis();

      health--;

      Serial.print("HIT! Health = ");
      Serial.println(health);

      flashLED(1, 150);

      if (health <= 0) {
        Serial.println("TARGET DEFEATED!");

        flashLED(8, 80);

        health = 5;
        Serial.println("Target reset");
        Serial.println("Health = 5");
      }
    }

    IrReceiver.resume();
  }
}

void flashLED(int times, int speedMs) {
  for (int i = 0; i < times; i++) {
    digitalWrite(LED_PIN, HIGH);
    delay(speedMs);
    digitalWrite(LED_PIN, LOW);
    delay(speedMs);
  }
}