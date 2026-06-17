#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>
#include <EEPROM.h>
#include <SD.h>

// ==========================================
// SISTEM KONFİGÜRASYONU
// ==========================================
#define TFT_CS     13
#define TFT_RST    9  
#define TFT_DC     10 
#define SD_CS      53
#define BUZZER     40
#define BTN_LEFT   41
#define BTN_RIGHT  42
#define BTN_UP     1
#define BTN_DOWN   2

#define SCREEN_WIDTH 160
#define SCREEN_HEIGHT 128
#define DEBOUNCE_MS 50
#define MAX_PARTICLES 150
#define MAX_ANIMATIONS 50

// RENK PALETİ
#define COLOR_BG      ST7735_BLACK
#define COLOR_MENU_BG 0x0821
#define COLOR_TEXT    0xFFFF
#define COLOR_NEON_G  0x07E0
#define COLOR_NEON_B  0x001F
#define COLOR_NEON_P  0xF81F
#define COLOR_CYAN    0x07FF
#define COLOR_YELLOW  0xFFE0
#define COLOR_RED     0xF800
#define COLOR_ORANGE  0xFD20
#define COLOR_PURPLE  0x780F
#define COLOR_LIME    0x3FE0

// EEPROM ADRESLERİ
#define EEPROM_SNAKE_SCORE    0
#define EEPROM_PONG_SCORE     2
#define EEPROM_FLAPPY_SCORE   4
#define EEPROM_SPACE_SCORE    6
#define EEPROM_BREAKOUT_SCORE 8
#define EEPROM_SAVE_DATA      100

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);
File sdRoot;

// ==========================================
// PARTICLE SYSTEM
// ==========================================
struct Particle {
  float x, y;
  float vx, vy;
  uint16_t color;
  int lifetime;
  int maxLifetime;
  bool active;
};

Particle particles[MAX_PARTICLES];
int particleCount = 0;

void initParticles() {
  for (int i = 0; i < MAX_PARTICLES; i++) {
    particles[i].active = false;
  }
  particleCount = 0;
}

void emitParticles(float x, float y, uint16_t color, int count, int lifetime) {
  for (int i = 0; i < count && particleCount < MAX_PARTICLES; i++) {
    for (int j = 0; j < MAX_PARTICLES; j++) {
      if (!particles[j].active) {
        particles[j].x = x;
        particles[j].y = y;
        particles[j].vx = (random(-30, 30)) / 10.0;
        particles[j].vy = (random(-30, 30)) / 10.0;
        particles[j].color = color;
        particles[j].lifetime = lifetime;
        particles[j].maxLifetime = lifetime;
        particles[j].active = true;
        particleCount++;
        break;
      }
    }
  }
}

void updateParticles() {
  for (int i = 0; i < MAX_PARTICLES; i++) {
    if (particles[i].active) {
      particles[i].x += particles[i].vx;
      particles[i].y += particles[i].vy;
      particles[i].vy += 0.2; // Gravity
      particles[i].lifetime--;

      uint16_t fadeColor = particles[i].color;
      if (particles[i].lifetime < 20) {
        fadeColor = ST7735_BLACK;
      }

      tft.fillRect((int)particles[i].x, (int)particles[i].y, 2, 2, fadeColor);

      if (particles[i].lifetime <= 0) {
        particles[i].active = false;
        particleCount--;
      }
    }
  }
}

// ==========================================
// ANIMATION ENGINE
// ==========================================
struct Animation {
  float startVal, endVal, currentVal;
  int duration, elapsed;
  uint8_t easeType; // 0: Linear, 1: EaseIn, 2: EaseOut
  bool active;
  int type; // 0: Sprite, 1: Color, 2: Scale
};

Animation animations[MAX_ANIMATIONS];

void initAnimations() {
  for (int i = 0; i < MAX_ANIMATIONS; i++) {
    animations[i].active = false;
  }
}

void addAnimation(float start, float end, int duration, uint8_t easeType) {
  for (int i = 0; i < MAX_ANIMATIONS; i++) {
    if (!animations[i].active) {
      animations[i].startVal = start;
      animations[i].endVal = end;
      animations[i].currentVal = start;
      animations[i].duration = duration;
      animations[i].elapsed = 0;
      animations[i].easeType = easeType;
      animations[i].active = true;
      break;
    }
  }
}

float easeOut(float t) {
  return t * t;
}

float easeIn(float t) {
  return t * (2 - t);
}

void updateAnimations() {
  for (int i = 0; i < MAX_ANIMATIONS; i++) {
    if (animations[i].active) {
      animations[i].elapsed++;
      float progress = (float)animations[i].elapsed / animations[i].duration;
      
      if (progress > 1.0) progress = 1.0;

      float easedProgress = progress;
      if (animations[i].easeType == 1) easedProgress = easeOut(progress);
      else if (animations[i].easeType == 2) easedProgress = easeIn(progress);

      animations[i].currentVal = animations[i].startVal + 
                                  (animations[i].endVal - animations[i].startVal) * easedProgress;

      if (animations[i].elapsed >= animations[i].duration) {
        animations[i].active = false;
      }
    }
  }
}

// ==========================================
// SAVE SYSTEM (EEPROM + SD CARD)
// ==========================================
struct GameSave {
  int gameType; // 1-5
  int score;
  int level;
  unsigned long timestamp;
  char gameName[20];
};

void saveGameState(int gameType, int score, int level, const char* name) {
  GameSave save;
  save.gameType = gameType;
  save.score = score;
  save.level = level;
  save.timestamp = millis();
  strcpy(save.gameName, name);

  // EEPROM'a kaydet
  int addr = EEPROM_SAVE_DATA;
  byte* ptr = (byte*)&save;
  for (int i = 0; i < sizeof(GameSave); i++) {
    EEPROM.write(addr + i, ptr[i]);
  }

  // SD Karta da kaydet (varsa)
  if (SD.begin(SD_CS)) {
    char filename[32];
    sprintf(filename, "/SAVES/%s_%d.sav", name, gameType);
    File f = SD.open(filename, FILE_WRITE);
    if (f) {
      f.write(ptr, sizeof(GameSave));
      f.close();
    }
  }
}

GameSave loadGameState() {
  GameSave save;
  int addr = EEPROM_SAVE_DATA;
  byte* ptr = (byte*)&save;
  for (int i = 0; i < sizeof(GameSave); i++) {
    ptr[i] = EEPROM.read(addr + i);
  }
  return save;
}

// ==========================================
// PACKAGE SYSTEM (.ARCADE formatı)
// ==========================================
struct ArcadePackage {
  char packageName[32];
  char gameTitle[32];
  int gameType;
  int versionMajor, versionMinor;
  int gameDataSize;
  byte checksum;
};

void loadPackageFromSD(const char* packageName) {
  if (!SD.begin(SD_CS)) {
    tft.fillScreen(COLOR_BG);
    tft.setCursor(20, 60);
    tft.setTextColor(COLOR_RED);
    tft.print("SD KART BASARISIZ!");
    delay(2000);
    return;
  }

  char filename[64];
  sprintf(filename, "/PACKAGES/%s.arcade", packageName);
  
  File f = SD.open(filename);
  if (!f) {
    return;
  }

  ArcadePackage pkg;
  f.read((byte*)&pkg, sizeof(ArcadePackage));
  f.close();
}

// ==========================================
// GLOBAL SISTEM DEĞİŞKENLERİ
// ==========================================
int gameState = 0;
int menuSelection = 1;
int gameDifficulty = 1;
bool isPaused = false;
int currentScore = 0;
int highScores[5] = {0, 0, 0, 0, 0};

unsigned long lastButtonPress[5] = {0, 0, 0, 0, 0};
bool lastButtonState[5] = {HIGH, HIGH, HIGH, HIGH, HIGH};

// SNAKE
int snakeX[40], snakeY[40];
int snakeLength = 3;
int snakeDir = 1;
int foodX, foodY;
bool snakeGameOver = false;
unsigned long lastSnakeUpdate = 0;
int powerupX = -1, powerupY = -1;
int powerupType = 0;
unsigned long powerupSpawnTime = 0;

// PONG
int paddleY = 50;
const int paddleX = 145;
const int paddleWidth = 4;
const int paddleHeight = 22;
int ballX = 20, ballY = 64;
int ballDX = 3, ballDY = 2;
int pongScore = 0;
bool pongGameOver = false;
int paddleSpeed = 3;

// FLAPPY
float birdY = 64;
float birdVelocity = 0;
float gravity = 0.4;
float jumpStrength = -3.5;
int pipeX = 160;
int pipeGapY = 50;
int pipeGapHeight = 35;
int flappyScore = 0;
bool flappyGameOver = false;
int pipeSpeed = 2;

// SPACE
int playerShipX = 75;
int laserX = -1, laserY = -1;
int alienX = 20, alienY = 25;
int alienDX = 2;
int spaceScore = 0;
bool spaceGameOver = false;
int alienSpeed = 2;

// BREAKOUT
int paddleXB = 70;
const int paddleWidthB = 20;
const int paddleHeightB = 4;
int ballXB = 80, ballYB = 100;
int ballDXB = 2, ballDYB = -3;
int breakoutScore = 0;
bool breakoutGameOver = false;
bool bricks[8][4] = {{1,1,1,1,1,1,1,1},{1,1,1,1,1,1,1,1},{1,1,1,1,1,1,1,1},{1,1,1,1,1,1,1,1}};

// ==========================================
// SES EFEKTLERİ
// ==========================================
void playSound(int freq, int duration) {
  tone(BUZZER, freq, duration);
}

void playWinSound() {
  for(int i = 0; i < 3; i++) {
    playSound(800, 100); delay(50);
    playSound(1000, 100); delay(50);
  }
  emitParticles(80, 64, COLOR_YELLOW, 30, 50);
}

void playLoseSound() {
  playSound(200, 200); delay(100);
  playSound(150, 300);
}

void playMenuSound() {
  for(int i=400; i<1200; i+=150) {
    playSound(i, 40); delay(40);
  }
}

void playPauseSound() {
  playSound(600, 100); delay(50);
  playSound(800, 100);
}

// ==========================================
// BUTON İŞLEMLERİ
// ==========================================
bool buttonPressed(int buttonPin, int index) {
  bool currentState = digitalRead(buttonPin);
  
  if (currentState == LOW && lastButtonState[index] == HIGH) {
    if (millis() - lastButtonPress[index] > DEBOUNCE_MS) {
      lastButtonPress[index] = millis();
      lastButtonState[index] = currentState;
      return true;
    }
  } else if (currentState == HIGH) {
    lastButtonState[index] = HIGH;
  }
  
  return false;
}

// ==========================================
// EEPROM YÖNETİMİ
// ==========================================
void loadHighScores() {
  highScores[0] = EEPROM.read(EEPROM_SNAKE_SCORE) * 256 + EEPROM.read(EEPROM_SNAKE_SCORE + 1);
  highScores[1] = EEPROM.read(EEPROM_PONG_SCORE) * 256 + EEPROM.read(EEPROM_PONG_SCORE + 1);
  highScores[2] = EEPROM.read(EEPROM_FLAPPY_SCORE) * 256 + EEPROM.read(EEPROM_FLAPPY_SCORE + 1);
  highScores[3] = EEPROM.read(EEPROM_SPACE_SCORE) * 256 + EEPROM.read(EEPROM_SPACE_SCORE + 1);
  highScores[4] = EEPROM.read(EEPROM_BREAKOUT_SCORE) * 256 + EEPROM.read(EEPROM_BREAKOUT_SCORE + 1);
}

void saveHighScore(int gameIndex, int score) {
  if (score > highScores[gameIndex]) {
    highScores[gameIndex] = score;
    int addr = EEPROM_SNAKE_SCORE + (gameIndex * 2);
    EEPROM.write(addr, score / 256);
    EEPROM.write(addr + 1, score % 256);
    playWinSound();
  }
}

// ==========================================
// SETUP & LOOP
// ==========================================
void setup() {
  Serial.begin(9600);
  
  pinMode(BTN_LEFT, INPUT_PULLUP);
  pinMode(BTN_RIGHT, INPUT_PULLUP);
  pinMode(BTN_UP, INPUT_PULLUP);
  pinMode(BTN_DOWN, INPUT_PULLUP);
  pinMode(BUZZER, OUTPUT);

  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1);
  tft.fillScreen(COLOR_BG);
  
  initParticles();
  initAnimations();
  loadHighScores();
  
  playMenuSound();
  drawMenu();
}

void loop() {
  updateAnimations();
  updateParticles();

  if (gameState != 0 && gameState != 99) {
    if (buttonPressed(BTN_DOWN, 3)) {
      isPaused = !isPaused;
      playPauseSound();
      if (isPaused) drawPauseScreen();
      delay(100);
    }
  }

  if (isPaused) {
    delay(50);
    return;
  }

  if (gameState == 0) {
    handleMenu();
  } else if (gameState == 1) {
    playSnake();
  } else if (gameState == 2) {
    playPong();
  } else if (gameState == 3) {
    playFlappy();
  } else if (gameState == 4) {
    playSpace();
  } else if (gameState == 5) {
    playBreakout();
  } else if (gameState == 99) {
    drawSettingsMenu();
  }
  
  delay(15);
}

// ==========================================
// PAUSE EKRANI
// ==========================================
void drawPauseScreen() {
  tft.fillRect(30, 45, 100, 40, COLOR_MENU_BG);
  tft.drawRect(30, 45, 100, 40, COLOR_CYAN);
  tft.setCursor(45, 52);
  tft.setTextColor(COLOR_YELLOW);
  tft.setTextSize(2);
  tft.print("DURDU!");
  tft.setTextSize(1);
  tft.setTextColor(COLOR_TEXT);
  tft.setCursor(35, 75);
  tft.print("DEVAM: ASAGI");
}

// ==========================================
// MENÜ SİSTEMİ
// ==========================================
void drawMenu() {
  tft.fillScreen(COLOR_BG);
  
  tft.fillRect(0, 0, 160, 24, COLOR_MENU_BG);
  tft.setCursor(8, 5);
  tft.setTextColor(COLOR_CYAN);
  tft.setTextSize(2);
  tft.print("ARCADE OS");
  tft.drawFastHLine(0, 24, 160, COLOR_NEON_P);

  tft.setTextSize(1);
  
  const char* menuItems[] = {
    "[1] SNAKE",
    "[2] PONG", 
    "[3] FLAPPY",
    "[4] SPACE INV",
    "[5] BREAKOUT",
    "[6] AYARLAR"
  };
  
  uint16_t menuColors[] = {COLOR_NEON_G, COLOR_YELLOW, COLOR_ORANGE, COLOR_NEON_P, COLOR_LIME, COLOR_CYAN};

  for (int i = 0; i < 6; i++) {
    int yPos = 35 + (i * 14);
    if (menuSelection == i + 1) {
      tft.fillRect(5, yPos, 150, 12, COLOR_NEON_B);
      tft.setTextColor(COLOR_TEXT);
    } else {
      tft.setTextColor(menuColors[i]);
    }
    tft.setCursor(10, yPos + 1);
    tft.print(menuItems[i]);
  }
  
  tft.setTextColor(COLOR_TEXT);
  tft.setCursor(5, 115);
  tft.print("SEC: SOL/SAG | BASLA: YUKARI");
}

void handleMenu() {
  if (buttonPressed(BTN_RIGHT, 1)) {
    menuSelection++;
    if(menuSelection > 6) menuSelection = 1;
    playSound(700, 20);
    drawMenu();
  }
  if (buttonPressed(BTN_LEFT, 0)) {
    menuSelection--;
    if(menuSelection < 1) menuSelection = 6;
    playSound(700, 20);
    drawMenu();
  }
  if (buttonPressed(BTN_UP, 4)) {
    playSound(1100, 80);
    if (menuSelection == 6) {
      gameState = 99;
    } else {
      gameState = menuSelection;
    }
    tft.fillScreen(COLOR_BG);
    isPaused = false;
    
    if (gameState == 1) resetSnake();
    else if (gameState == 2) resetPong();
    else if (gameState == 3) resetFlappy();
    else if (gameState == 4) resetSpace();
    else if (gameState == 5) resetBreakout();
  }
}

// ==========================================
// AYARLAR MENÜSÜ
// ==========================================
void drawSettingsMenu() {
  tft.fillScreen(COLOR_BG);
  tft.fillRect(0, 0, 160, 20, COLOR_MENU_BG);
  tft.setCursor(40, 5);
  tft.setTextColor(COLOR_CYAN);
  tft.setTextSize(1);
  tft.print("AYARLAR");
  tft.drawFastHLine(0, 20, 160, COLOR_NEON_P);

  tft.setTextColor(COLOR_TEXT);
  tft.setCursor(10, 35);
  tft.print("Zorluk:");
  tft.setCursor(100, 35);
  if (gameDifficulty == 1) tft.setTextColor(COLOR_NEON_G);
  else if (gameDifficulty == 2) tft.setTextColor(COLOR_YELLOW);
  else tft.setTextColor(COLOR_RED);
  tft.print(gameDifficulty == 1 ? "KOLAY" : gameDifficulty == 2 ? "ORTA" : "ZOR");

  tft.setTextColor(COLOR_TEXT);
  tft.setCursor(10, 55);
  tft.print("En Yuksek:");
  for (int i = 0; i < 5; i++) {
    tft.setCursor(10, 70 + (i * 10));
    tft.print("["); tft.print(i+1); tft.print("] ");
    tft.print(highScores[i]);
  }

  tft.setTextColor(COLOR_YELLOW);
  tft.setCursor(10, 115);
  tft.print("SOL/SAG: Degistir | YUKARI: Geri");

  if (buttonPressed(BTN_RIGHT, 1)) {
    gameDifficulty++;
    if (gameDifficulty > 3) gameDifficulty = 1;
    playSound(700, 20);
  }
  if (buttonPressed(BTN_LEFT, 0)) {
    gameDifficulty--;
    if (gameDifficulty < 1) gameDifficulty = 3;
    playSound(700, 20);
  }
  if (buttonPressed(BTN_UP, 4)) {
    gameState = 0;
    playSound(700, 50);
    drawMenu();
  }
}

// ==========================================
// GAME OVER EKRANI
// ==========================================
void showGameOverScreen(int finalScore, int gameIndex) {
  saveHighScore(gameIndex, finalScore);
  
  tft.fillScreen(COLOR_BG);
  tft.fillRect(10, 30, 140, 70, COLOR_MENU_BG);
  tft.drawRect(10, 30, 140, 70, COLOR_RED);
  
  tft.setCursor(30, 40);
  tft.setTextColor(COLOR_RED);
  tft.setTextSize(2);
  tft.print("OYUN BITTI!");
  
  tft.setTextSize(1);
  tft.setTextColor(COLOR_YELLOW);
  tft.setCursor(20, 62);
  tft.print("SKOR: "); tft.print(finalScore);
  
  tft.setTextColor(COLOR_CYAN);
  tft.setCursor(20, 74);
  tft.print("EN YK: "); tft.print(highScores[gameIndex]);
  
  tft.setTextColor(COLOR_TEXT);
  tft.setCursor(20, 86);
  tft.print("MENUE: HERHANGI TUS");
  
  playLoseSound();
  
  while(true) {
    if(buttonPressed(BTN_LEFT, 0) || buttonPressed(BTN_RIGHT, 1) || 
       buttonPressed(BTN_UP, 4) || buttonPressed(BTN_DOWN, 3)){
      gameState = 0;
      isPaused = false;
      drawMenu();
      delay(300);
      break;
    }
    delay(10);
  }
}

// ==========================================
// OYUN 1: SNAKE
// ==========================================
void resetSnake() {
  snakeLength = 4;
  snakeDir = 1;
  snakeGameOver = false;
  currentScore = 0;
  for (int i = 0; i < snakeLength; i++) {
    snakeX[i] = 40 - (i * 4);
    snakeY[i] = 64;
  }
  powerupX = -1;
  powerupY = -1;
  spawnFood();
}

void spawnFood() {
  foodX = (random(2, 38) * 4);
  foodY = (random(4, 29) * 4);
}

void spawnPowerup() {
  if (random(0, 100) < 30) {
    powerupX = (random(2, 38) * 4);
    powerupY = (random(4, 29) * 4);
    powerupType = random(0, 3);
    powerupSpawnTime = millis();
  }
}

void playSnake() {
  if (snakeGameOver) {
    showGameOverScreen(currentScore, 0);
    return;
  }

  int snakeSpeed = 90;
  if (gameDifficulty == 2) snakeSpeed = 70;
  else if (gameDifficulty == 3) snakeSpeed = 50;

  if (buttonPressed(BTN_UP, 4) && snakeDir != 2) snakeDir = 0;
  if (buttonPressed(BTN_RIGHT, 1) && snakeDir != 3) snakeDir = 1;
  if (buttonPressed(BTN_DOWN, 3) && snakeDir != 0) snakeDir = 2;
  if (buttonPressed(BTN_LEFT, 0) && snakeDir != 1) snakeDir = 3;

  if (millis() - lastSnakeUpdate > snakeSpeed) {
    lastSnakeUpdate = millis();
    tft.fillRect(snakeX[snakeLength - 1], snakeY[snakeLength - 1], 4, 4, COLOR_BG);

    for (int i = snakeLength - 1; i > 0; i--) {
      snakeX[i] = snakeX[i - 1];
      snakeY[i] = snakeY[i - 1];
    }

    if (snakeDir == 0) snakeY[0] -= 4;
    if (snakeDir == 1) snakeX[0] += 4;
    if (snakeDir == 2) snakeY[0] += 4;
    if (snakeDir == 3) snakeX[0] -= 4;

    if (snakeX[0] < 0 || snakeX[0] >= 160 || snakeY[0] < 12 || snakeY[0] >= 128) {
      snakeGameOver = true;
      playLoseSound();
    }
    for (int i = 1; i < snakeLength; i++) {
      if (snakeX[0] == snakeX[i] && snakeY[0] == snakeY[i]) {
        snakeGameOver = true;
        playLoseSound();
      }
    }

    if (snakeX[0] == foodX && snakeY[0] == foodY) {
      playSound(950, 25);
      if (snakeLength < 40) snakeLength++;
      currentScore = snakeLength - 4;
      spawnFood();
      emitParticles(foodX, foodY, COLOR_NEON_P, 20, 40);
      if (random(0, 100) < 25) spawnPowerup();
    }

    if (powerupX != -1 && snakeX[0] == powerupX && snakeY[0] == powerupY) {
      playWinSound();
      if (powerupType == 0 && snakeLength < 38) snakeLength += 2;
      else if (powerupType == 1) currentScore += 5;
      powerupX = -1;
    }

    if (powerupX != -1 && millis() - powerupSpawnTime > 5000) {
      powerupX = -1;
    }

    tft.fillRect(foodX, foodY, 4, 4, COLOR_NEON_P);
    if (powerupX != -1) {
      uint16_t pwColor = (powerupType == 0) ? COLOR_YELLOW : (powerupType == 1) ? COLOR_ORANGE : COLOR_LIME;
      tft.fillRect(powerupX, powerupY, 4, 4, pwColor);
    }

    tft.fillRect(snakeX[0], snakeY[0], 4, 4, COLOR_NEON_G);
    
    tft.fillRect(0, 0, 160, 11, COLOR_NEON_B);
    tft.setCursor(5, 2);
    tft.setTextColor(COLOR_TEXT);
    tft.print("SNAKE | SKOR: ");
    tft.print(currentScore);
  }
}

// ==========================================
// OYUN 2: PONG
// ==========================================
void resetPong() {
  pongScore = 0;
  ballX = 20;
  ballY = 64;
  ballDX = 3;
  ballDY = 2;
  paddleY = 50;
  pongGameOver = false;
  currentScore = 0;
  paddleSpeed = (gameDifficulty == 3) ? 5 : 3;
}

void playPong() {
  if (pongGameOver) {
    showGameOverScreen(currentScore, 1);
    return;
  }

  tft.fillRect(paddleX, paddleY, paddleWidth, paddleHeight, COLOR_BG);
  if (digitalRead(BTN_UP) == LOW) paddleY -= paddleSpeed;
  if (digitalRead(BTN_DOWN) == LOW) paddleY += paddleSpeed;
  if (paddleY < 12) paddleY = 12;
  if (paddleY > 128 - paddleHeight) paddleY = 128 - paddleHeight;
  tft.fillRect(paddleX, paddleY, paddleWidth, paddleHeight, COLOR_CYAN);

  tft.fillRect(ballX, ballY, 4, 4, COLOR_BG);
  ballX += ballDX;
  ballY += ballDY;

  if (ballY < 12 || ballY > 124) {
    ballDY = -ballDY;
    playSound(450, 10);
  }
  if (ballX < 0) {
    ballDX = -ballDX;
    playSound(450, 10);
  }

  if (ballX >= paddleX - 4 && ballX <= paddleX && ballY >= paddleY && ballY <= paddleY + paddleHeight) {
    ballDX = -ballDX;
    pongScore++;
    currentScore = pongScore;
    playSound(800, 15);
    emitParticles(ballX, ballY, COLOR_CYAN, 15, 30);
  }

  if (ballX > 160) {
    pongGameOver = true;
    playLoseSound();
  }

  tft.fillRect(ballX, ballY, 4, 4, COLOR_YELLOW);

  tft.fillRect(0, 0, 160, 11, COLOR_PURPLE);
  tft.setCursor(5, 2);
  tft.setTextColor(COLOR_TEXT);
  tft.print("PONG | SKOR: ");
  tft.print(currentScore);
}

// ==========================================
// OYUN 3: FLAPPY BIRD
// ==========================================
void resetFlappy() {
  birdY = 64;
  birdVelocity = 0;
  pipeX = 160;
  pipeGapY = random(30, 80);
  flappyScore = 0;
  flappyGameOver = false;
  currentScore = 0;
  pipeSpeed = (gameDifficulty == 3) ? 4 : 2;
  gravity = (gameDifficulty == 2) ? 0.5 : 0.4;
}

void playFlappy() {
  if (flappyGameOver) {
    showGameOverScreen(currentScore, 2);
    return;
  }

  if (buttonPressed(BTN_UP, 4) || buttonPressed(BTN_RIGHT, 1)) {
    birdVelocity = jumpStrength;
    playSound(700, 15);
  }

  tft.fillRect(15, (int)birdY, 8, 6, COLOR_BG);
  tft.fillRect(pipeX, 12, 12, 116, COLOR_BG);

  birdVelocity += gravity;
  birdY += birdVelocity;
  pipeX -= pipeSpeed;

  if (pipeX < -12) {
    pipeX = 160;
    pipeGapY = random(30, 85);
    flappyScore++;
    currentScore = flappyScore;
    playSound(900, 20);
    emitParticles(80, 64, COLOR_YELLOW, 25, 50);
  }

  if (birdY < 12 || birdY > 122) {
    flappyGameOver = true;
    playLoseSound();
  }
  if (pipeX < 23 && pipeX > 7) {
    if (birdY < pipeGapY || birdY + 6 > pipeGapY + pipeGapHeight) {
      flappyGameOver = true;
      playLoseSound();
    }
  }

  tft.fillRect(pipeX, 12, 12, pipeGapY - 12, COLOR_NEON_G);
  tft.fillRect(pipeX, pipeGapY + pipeGapHeight, 12, 128 - (pipeGapY + pipeGapHeight), COLOR_NEON_G);
  tft.fillRect(15, (int)birdY, 8, 6, COLOR_YELLOW);
  tft.fillRect(21, (int)birdY + 2, 2, 2, COLOR_ORANGE);

  tft.fillRect(0, 0, 160, 11, COLOR_ORANGE);
  tft.setCursor(5, 2);
  tft.setTextColor(COLOR_TEXT);
  tft.print("FLAPPY | SKOR: ");
  tft.print(currentScore);
}

// ==========================================
// OYUN 4: SPACE INVADERS
// ==========================================
void resetSpace() {
  playerShipX = 75;
  laserX = -1;
  laserY = -1;
  alienX = 20;
  alienY = 25;
  alienDX = 2;
  spaceScore = 0;
  spaceGameOver = false;
  currentScore = 0;
  alienSpeed = (gameDifficulty == 3) ? 4 : 2;
}

void playSpace() {
  if (spaceGameOver) {
    showGameOverScreen(currentScore, 3);
    return;
  }

  tft.fillRect(playerShipX, 115, 12, 6, COLOR_BG);
  if (buttonPressed(BTN_LEFT, 0)) playerShipX -= 3;
  if (buttonPressed(BTN_RIGHT, 1)) playerShipX += 3;
  if (playerShipX < 0) playerShipX = 0;
  if (playerShipX > 148) playerShipX = 148;
  tft.fillRect(playerShipX, 115, 12, 6, COLOR_CYAN);

  if (buttonPressed(BTN_UP, 4) && laserY == -1) {
    laserX = playerShipX + 5;
    laserY = 112;
    playSound(1100, 10);
  }

  if (laserY != -1) {
    tft.fillRect(laserX, laserY, 2, 4, COLOR_BG);
    laserY -= 5;
    if (laserY < 12) {
      laserY = -1;
    } else {
      tft.fillRect(laserX, laserY, 2, 4, COLOR_RED);
    }
  }

  tft.fillRect(alienX, alienY, 14, 8, COLOR_BG);
  alienX += alienDX;
  if (alienX < 5 || alienX > 140) {
    alienDX = -alienDX;
    alienY += 6;
  }
  tft.fillRect(alienX, alienY, 14, 8, COLOR_NEON_P);

  if (laserY != -1 && laserX >= alienX && laserX <= alienX + 14 && laserY >= alienY && laserY <= alienY + 8) {
    playSound(300, 30);
    emitParticles(alienX, alienY, COLOR_ORANGE, 30, 60);
    
    alienX = random(10, 120);
    alienY = random(20, 50);
    laserY = -1;
    spaceScore++;
    currentScore = spaceScore;
  }

  if (alienY >= 110) {
    spaceGameOver = true;
    playLoseSound();
  }

  tft.fillRect(0, 0, 160, 11, COLOR_MENU_BG);
  tft.setCursor(5, 2);
  tft.setTextColor(COLOR_TEXT);
  tft.print("SPACE | SKOR: ");
  tft.print(currentScore);
}

// ==========================================
// OYUN 5: BREAKOUT / BRICK BREAKER
// ==========================================
void resetBreakout() {
  paddleXB = 70;
  ballXB = 80;
  ballYB = 100;
  ballDXB = 2;
  ballDYB = -3;
  breakoutScore = 0;
  breakoutGameOver = false;
  currentScore = 0;
  
  for (int i = 0; i < 4; i++) {
    for (int j = 0; j < 8; j++) {
      bricks[i][j] = true;
    }
  }
}

void playBreakout() {
  if (breakoutGameOver) {
    showGameOverScreen(currentScore, 4);
    return;
  }

  tft.fillRect(paddleXB, 108, paddleWidthB, paddleHeightB, COLOR_BG);
  if (buttonPressed(BTN_LEFT, 0)) paddleXB -= 4;
  if (buttonPressed(BTN_RIGHT, 1)) paddleXB += 4;
  if (paddleXB < 0) paddleXB = 0;
  if (paddleXB > 140) paddleXB = 140;
  tft.fillRect(paddleXB, 108, paddleWidthB, paddleHeightB, COLOR_CYAN);

  tft.fillRect(ballXB, ballYB, 4, 4, COLOR_BG);
  ballXB += ballDXB;
  ballYB += ballDYB;

  if (ballXB <= 0 || ballXB >= 156) ballDXB = -ballDXB;
  if (ballYB <= 12) ballDYB = -ballDYB;

  if (ballYB >= 104 && ballYB <= 112 && ballXB >= paddleXB && ballXB <= paddleXB + paddleWidthB) {
    ballDYB = -ballDYB;
    playSound(800, 15);
    emitParticles(ballXB, ballYB, COLOR_CYAN, 15, 30);
  }

  if (ballYB > 125) {
    breakoutGameOver = true;
    playLoseSound();
  }

  for (int i = 0; i < 4; i++) {
    for (int j = 0; j < 8; j++) {
      if (bricks[i][j]) {
        int brickX = 5 + (j * 19);
        int brickY = 25 + (i * 12);
        
        uint16_t brickColor;
        if (i == 0) brickColor = COLOR_RED;
        else if (i == 1) brickColor = COLOR_ORANGE;
        else if (i == 2) brickColor = COLOR_YELLOW;
        else brickColor = COLOR_NEON_G;

        tft.fillRect(brickX, brickY, 18, 10, brickColor);

        if (ballXB >= brickX && ballXB <= brickX + 18 && 
            ballYB >= brickY && ballYB <= brickY + 10) {
          bricks[i][j] = false;
          ballDYB = -ballDYB;
          breakoutScore += (4 - i);
          currentScore = breakoutScore;
          playSound(950, 25);
          emitParticles(brickX + 9, brickY + 5, brickColor, 20, 40);
        }
      }
    }
  }

  tft.fillRect(ballXB, ballYB, 4, 4, COLOR_YELLOW);

  bool allBroken = true;
  for (int i = 0; i < 4; i++) {
    for (int j = 0; j < 8; j++) {
      if (bricks[i][j]) allBroken = false;
    }
  }
  
  if (allBroken) {
    playWinSound();
    delay(1000);
    resetBreakout();
    return;
  }

  tft.fillRect(0, 0, 160, 11, COLOR_PURPLE);
  tft.setCursor(5, 2);
  tft.setTextColor(COLOR_TEXT);
  tft.print("BREAKOUT | SKOR: ");
  tft.print(currentScore);
}
