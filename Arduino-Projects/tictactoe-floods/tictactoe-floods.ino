#include <Adafruit_NeoPixel.h>

#define NUMPIXELS 9
#define DATA_PIN   4

uint8_t board[9];
uint8_t currentPlayer = 1;
bool gameOver = false;

Adafruit_NeoPixel strip(NUMPIXELS, DATA_PIN, NEO_GRB + NEO_KHZ800);

const uint8_t buttonPins[9] = {2, 3, 6, 7, 8, 9, 10, 11, 12};
const uint8_t resetPin = A0;

unsigned long lastDebounceTime[10] = {0};
const unsigned long debounceDelay = 50;
bool lastButtonState[10] = {0};
bool buttonPressed[10] = {0};

uint32_t COLOR_WHITE;
uint32_t COLOR_RED;
uint32_t COLOR_GREEN;
uint32_t COLOR_BLACK;

const uint8_t wins[8][3] = {
  {0, 1, 2}, {3, 4, 5}, {6, 7, 8},
  {0, 3, 6}, {1, 4, 7}, {2, 5, 8},
  {0, 4, 8}, {2, 4, 6}
};

void setup() {
  Serial.begin(9600);
  Serial.println("Tic-Tac-Toe Game Starting (NeoPixel version)...");

  strip.begin();
  strip.show();

  COLOR_WHITE = strip.Color(255, 255, 255);
  COLOR_RED   = strip.Color(255, 0, 0);
  COLOR_GREEN = strip.Color(0, 255, 0);
  COLOR_BLACK = strip.Color(0, 0, 0);

  for (int i = 0; i < 9; i++) {
    pinMode(buttonPins[i], INPUT_PULLUP);
    board[i] = 0;
  }

  pinMode(resetPin, INPUT_PULLUP);

  updateBoard();
}

void loop() {
  if (!gameOver) {
    for (int i = 0; i < 9; i++) {
      checkButton(i);
    }
  }

  checkResetButton();
}

void checkButton(int index) {
  bool reading = !digitalRead(buttonPins[index]);
  if (reading != lastButtonState[index]) {
    lastDebounceTime[index] = millis();
  }

  if ((millis() - lastDebounceTime[index]) > debounceDelay) {
    if (reading && !buttonPressed[index]) {
      buttonPressed[index] = true;
      Serial.print("Button pressed: ");
      Serial.println(index);
      handleMove(index);
    }
    if (!reading) {
      buttonPressed[index] = false;
    }
  }

  lastButtonState[index] = reading;
}

void checkResetButton() {
  static bool lastResetState = false;
  static unsigned long lastResetTime = 0;
  bool reading = !digitalRead(resetPin);

  if (reading != lastResetState) {
    lastResetTime = millis();
  }

  if ((millis() - lastResetTime) > debounceDelay) {
    if (reading && !lastResetState) {
      Serial.println("Reset button pressed!");
      resetGame();
    }
  }

  lastResetState = reading;
}

void handleMove(int index) {
  if (board[index] == 0 && !gameOver) {
    board[index] = currentPlayer;
    Serial.print("Player ");
    Serial.print(currentPlayer);
    Serial.print(" selects square ");
    Serial.println(index);
    printBoardState();
    
    updateBoard();

    if (checkWin(currentPlayer)) {
      Serial.print("Player ");
      Serial.print(currentPlayer);
      Serial.println(" wins!");
      gameOver = true;
      flashColor(currentPlayer == 1 ? COLOR_RED : COLOR_GREEN);
    } else if (isDraw()) {
      Serial.println("It's a draw (Cat's Game)!");
      gameOver = true;
      flashColor(COLOR_WHITE);
    } else {
      currentPlayer = (currentPlayer == 1) ? 2 : 1;
      Serial.print("Next turn: Player ");
      Serial.println(currentPlayer);
    }
  }
}

bool checkWin(uint8_t player) {
  for (int i = 0; i < 8; i++) {
    if (board[wins[i][0]] == player &&
        board[wins[i][1]] == player &&
        board[wins[i][2]] == player) {
      return true;
    }
  }
  return false;
}

bool isDraw() {
  for (int i = 0; i < 9; i++) {
    if (board[i] == 0) return false;
  }
  return true;
}

void updateBoard() {
  for (int i = 0; i < 9; i++) {
    if (board[i] == 0) {
      strip.setPixelColor(i, COLOR_WHITE);
    } else if (board[i] == 1) {
      strip.setPixelColor(i, COLOR_RED);
    } else if (board[i] == 2) {
      strip.setPixelColor(i, COLOR_GREEN);
    }
  }
  strip.show();
}

void flashColor(uint32_t color) {
  for (int i = 0; i < 5; i++) {
    for (int j = 0; j < 9; j++) {
      strip.setPixelColor(j, color);
    }
    strip.show();
    delay(300);

    for (int j = 0; j < 9; j++) {
      strip.setPixelColor(j, COLOR_BLACK);
    }
    strip.show();
    delay(300);
  }
}

void resetGame() {
  for (int i = 0; i < 9; i++) {
    board[i] = 0;
  }
  currentPlayer = 1;
  gameOver = false;
  updateBoard();
  Serial.println("Game reset!");
}

void printBoardState() {
  Serial.println("Board State:");
  for (int i = 0; i < 9; i++) {
    Serial.print(board[i]);
    Serial.print(" ");
    if (i % 3 == 2) Serial.println();
  }
}
