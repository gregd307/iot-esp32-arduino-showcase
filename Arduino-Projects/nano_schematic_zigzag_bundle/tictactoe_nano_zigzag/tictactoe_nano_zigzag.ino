
#include <Adafruit_NeoPixel.h>

#define LED_PIN    6
#define LED_COUNT  9

const int buttonPins[9] = {2, 3, 4, 5, 7, 8, 9, 10, 11};
#define RESET_BUTTON A0

Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);

const int ledMap[9] = {0, 1, 2, 5, 4, 3, 6, 7, 8};

int board[9];
int currentPlayer = 1;
bool gameOver = false;

void setup() {
  Serial.begin(9600);
  strip.begin();
  strip.setBrightness(50);
  strip.show();

  for (int i = 0; i < 9; i++) {
    pinMode(buttonPins[i], INPUT_PULLUP);
    board[i] = 0;
  }
  pinMode(RESET_BUTTON, INPUT_PULLUP);
  resetBoard();
}

void loop() {
  if (digitalRead(RESET_BUTTON) == LOW) {
    Serial.println("Game reset button pressed.");
    resetBoard();
    delay(500);
    return;
  }

  if (!gameOver) {
    for (int i = 0; i < 9; i++) {
      if (digitalRead(buttonPins[i]) == LOW && board[i] == 0) {
        board[i] = currentPlayer;
        Serial.print("Player "); Serial.print(currentPlayer);
        Serial.print(" selects square "); Serial.println(i);
        updateLEDs();
        if (checkWin(currentPlayer)) {
          Serial.print("Player "); Serial.print(currentPlayer); Serial.println(" wins!");
          flashColor(currentPlayer == 1 ? strip.Color(255, 0, 0) : strip.Color(0, 255, 0));
          gameOver = true;
        } else if (checkDraw()) {
          Serial.println("It's a draw!");
          flashColor(strip.Color(255, 255, 255));
          gameOver = true;
        } else {
          currentPlayer = (currentPlayer == 1) ? 2 : 1;
        }
        delay(300);
      }
    }
  }
}

void resetBoard() {
  for (int i = 0; i < 9; i++) {
    board[i] = 0;
  }
  gameOver = false;
  currentPlayer = 1;
  updateLEDs();
  Serial.println("Board reset.");
}

void updateLEDs() {
  for (int i = 0; i < 9; i++) {
    int pix = ledMap[i];
    if (board[i] == 0) {
      strip.setPixelColor(pix, strip.Color(255, 255, 255));
    } else if (board[i] == 1) {
      strip.setPixelColor(pix, strip.Color(255, 0, 0));
    } else {
      strip.setPixelColor(pix, strip.Color(0, 255, 0));
    }
  }
  strip.show();
}

bool checkWin(int player) {
  const int winCombos[8][3] = {
    {0, 1, 2}, {3, 4, 5}, {6, 7, 8},
    {0, 3, 6}, {1, 4, 7}, {2, 5, 8},
    {0, 4, 8}, {2, 4, 6}
  };
  for (int i = 0; i < 8; i++) {
    if (board[winCombos[i][0]] == player &&
        board[winCombos[i][1]] == player &&
        board[winCombos[i][2]] == player) {
      return true;
    }
  }
  return false;
}

bool checkDraw() {
  for (int i = 0; i < 9; i++) {
    if (board[i] == 0) return false;
  }
  return true;
}

void flashColor(uint32_t color) {
  for (int i = 0; i < 5; i++) {
    for (int j = 0; j < 9; j++) {
      strip.setPixelColor(ledMap[j], color);
    }
    strip.show();
    delay(300);
    for (int j = 0; j < 9; j++) {
      strip.setPixelColor(ledMap[j], 0);
    }
    strip.show();
    delay(300);
  }
  updateLEDs();
}
