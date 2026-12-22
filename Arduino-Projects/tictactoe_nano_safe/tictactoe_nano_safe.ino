
#include <Adafruit_NeoPixel.h>

#define LED_PIN    6       // Data pin for NeoPixel strip
#define LED_COUNT  9       // Total number of NeoPixels (3x3 grid)

// Button pins for each square (adjust to your wiring)
const int buttonPins[9] = {2, 3, 4, 5, 7, 8, 9, 10, 11};
#define RESET_BUTTON A0

Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);

int board[9]; // 0 = empty, 1 = player1 (red), 2 = player2 (green)
int currentPlayer = 1;
bool gameOver = false;

void setup() {
  Serial.begin(9600);
  strip.begin();
  strip.setBrightness(50); // Lower brightness for Nano USB safety
  strip.show(); // Initialize all LEDs to 'off'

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
          flashColor(currentPlayer == 1 ? strip.Color(0, 255, 0) : strip.Color(255, 0, 0));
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
    if (board[i] == 0) {
      strip.setPixelColor(i, strip.Color(255, 255, 255)); // White
    } else if (board[i] == 1) {
      strip.setPixelColor(i, strip.Color(0, 255, 0)); // Green
    } else {
      strip.setPixelColor(i, strip.Color(255, 0, 0)); // Red
    }
  }
  strip.show();
}

bool checkWin(int player) {
  const int winCombos[8][3] = {
    {0, 1, 2}, {3,4,5}, {6, 7, 8}, // Rows
    {0, 3, 6}, {1, 4, 7}, {2, 5, 8}, // Columns
    {0, 4, 8}, {2, 4, 6}             // Diagonals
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
    for (int j = 0; j < LED_COUNT; j++) {
      strip.setPixelColor(j, color);
    }
    strip.show();
    delay(300);
    for (int j = 0; j < LED_COUNT; j++) {
      strip.setPixelColor(j, 0);
    }
    strip.show();
    delay(300);
  }
  updateLEDs();
}
