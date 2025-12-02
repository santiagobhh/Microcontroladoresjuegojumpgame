// src/Game.cpp
#include "Game.h"
#include <esp_timer.h>
#include <Arduino.h>

// Local constants 
#ifndef SPIKE_BASE_W
  #define SPIKE_BASE_W 19
#endif
#ifndef SPIKE_HEIGHT
  #define SPIKE_HEIGHT 38
#endif
#ifndef ORB_SIZE
  #define ORB_SIZE 22
#endif

// ---------------- Implemetnacion obstaculos ----------------
Obstacle::Obstacle() : x(0), w(0), h(0), speed(0), active(false), type(OB_SPIKE) {}
void Obstacle::spawn(float px, float pw, float ph, float sp, ObstacleType t) {
  x = px; w = pw; h = ph; speed = sp; active = true; type = t;
}
void Obstacle::update(float dt) { if (!active) return; x -= speed * dt; if (x + w < -20) active = false; }
bool Obstacle::isActive() const { return active; }
float Obstacle::getX() const { return x; }
float Obstacle::getW() const { return w; }
float Obstacle::getH() const { return h; }
float Obstacle::getSpeed() const { return speed; }
ObstacleType Obstacle::getType() const { return type; }
void Obstacle::deactivate() { active = false; }
void Obstacle::setX(float nx) { x = nx; }
void Obstacle::setSpeed(float s) { speed = s; }

// ---------------- Jumpgame ----------------
static const float GRAVITY_LOCAL = -900.0f;
static const float JUMP_VELOCITY_LOCAL = 380.0f;

JumpGame::JumpGame()
  : y(0), vy(0), onGround(true), cubeW(30), cubeX(0), dispW(320), dispH(240), groundPix(220),
    scale(1.0f), levelStartUs(0), state(MAIN_MENU), menuSelMain(0), menuSelGameOver(0),
    currentLevel(0), nextSpikeIndex(0), currentLevelDefs(nullptr), currentLevelCount(0),
    maxAirJumps(0), airJumpsUsed(0), remainingAirJumps(0),
    orbYellowCollected(false), orbTripleCollected(false), redOrbCollected(false), redOrbActive(false) {}

void JumpGame::setDisplaySize(int w, int h) {
  dispW = w;
  dispH = h;
  groundPix = dispH - 20;
  scale = 1.0f;
  cubeX = (float)(dispW / 2) - (float)(cubeW) / 2.0f;
}

void JumpGame::reset() {
  y = 0; vy = 0; onGround = true;
  for (int i = 0; i < MAX_OBS; ++i) obstacles[i].deactivate();
  state = RUNNING;
  menuSelGameOver = 0;
  levelStartUs = esp_timer_get_time();
  nextSpikeIndex = 0;
  maxAirJumps = 0; airJumpsUsed = 0; remainingAirJumps = 0;
  orbYellowCollected = orbTripleCollected = redOrbCollected = redOrbActive = false;
  cubeX = (float)(dispW / 2) - (float)(cubeW) / 2.0f;
}

void JumpGame::update(float dt) {
  if (state != RUNNING) return;
  vy += GRAVITY_LOCAL * dt;
  y += vy * dt;
  if (y < 0) { y = 0; vy = 0; onGround = true; airJumpsUsed = 0; }
  for (int i = 0; i < MAX_OBS; ++i) if (obstacles[i].isActive()) obstacles[i].update(dt);
  spawnFromLevel();
  checkCollisions();
}

void JumpGame::tryJump() {
  if (state != RUNNING) return;
  if (onGround) {
    vy = JUMP_VELOCITY_LOCAL; onGround = false; airJumpsUsed = 0;
    Serial.println("Salto desde suelo");
  } else {
    if (remainingAirJumps > 0) {
      vy = JUMP_VELOCITY_LOCAL; remainingAirJumps--; airJumpsUsed++;
      Serial.printf("Salto aereo usado, quedan: %d\n", remainingAirJumps);
    } else {
      Serial.println("Intento de salto aereo sin remainingAirJumps");
    }
  }
}

// Menus
void JumpGame::mainMenuLeft() { if (state == MAIN_MENU) { if (menuSelMain > 0) menuSelMain--; else menuSelMain = 2; } }
void JumpGame::mainMenuRight() { if (state == MAIN_MENU) { menuSelMain = (menuSelMain + 1) % 3; } }
void JumpGame::mainMenuConfirm() {
  if (state == MAIN_MENU) {
    currentLevel = menuSelMain;
    Serial.printf("Seleccionado NIVEL %d\n", currentLevel+1);
    if (currentLevel == 0) loadLevelDefs(level1_defs, level1_count);
    else if (currentLevel == 1) loadLevelDefs(level2_defs, level2_count);
    else loadLevelDefs(level3_defs, level3_count);
    reset();
  }
}
void JumpGame::menuLeft() { if (state == GAME_OVER || state == LEVEL_COMPLETE) { if (menuSelGameOver > 0) menuSelGameOver--; else menuSelGameOver = 1; } }
void JumpGame::menuRight() { if (state == GAME_OVER || state == LEVEL_COMPLETE) { menuSelGameOver = (menuSelGameOver + 1) % 2; } }
void JumpGame::menuConfirm() {
  if (state == GAME_OVER) {
    if (menuSelGameOver == 0) reset();
    else { state = MAIN_MENU; menuSelMain = 0; }
  } else if (state == LEVEL_COMPLETE) {
    if (menuSelGameOver == 0) { loadLevelDefs(currentLevelDefs, currentLevelCount); reset(); }
    else { state = MAIN_MENU; menuSelMain = 0; }
  }
}

void JumpGame::onCollision() { state = GAME_OVER; menuSelGameOver = 0; Serial.println("COLISION: GAME_OVER"); }
void JumpGame::completeLevel() { state = LEVEL_COMPLETE; menuSelGameOver = 0; Serial.println("LEVEL COMPLETE"); }

void JumpGame::loadLevelDefs(const SpikeDef* defs, int count) {
  currentLevelDefs = defs; currentLevelCount = count; nextSpikeIndex = 0;
  levelStartUs = esp_timer_get_time();
  for (int i = 0; i < MAX_OBS; ++i) obstacles[i].deactivate();
  maxAirJumps = 0; airJumpsUsed = 0; remainingAirJumps = 0;
  orbYellowCollected = orbTripleCollected = redOrbCollected = redOrbActive = false;
}

float JumpGame::getY() const { return y; }
float JumpGame::getVY() const { return vy; }
bool JumpGame::isOnGround() const { return onGround; }
float JumpGame::getCubeX() const { return cubeX; }
int JumpGame::getCubeW() const { return cubeW; }
int JumpGame::getGroundPix() const { return groundPix; }
Obstacle* JumpGame::getObstacles() { return (Obstacle*)obstacles; }
int JumpGame::getMaxObs() const { return MAX_OBS; }
GameState JumpGame::getState() const { return state; }
int JumpGame::getMenuSelMain() const { return menuSelMain; }
int JumpGame::getMenuSelGameOver() const { return menuSelGameOver; }
int JumpGame::getCurrentLevel() const { return currentLevel; }
int JumpGame::getMaxAirJumps() const { return maxAirJumps; }
int JumpGame::getRemainingAirJumps() const { return remainingAirJumps; }

void JumpGame::spawnFromLevel() {
  if (!currentLevelDefs) return;
  uint64_t nowUs = esp_timer_get_time();
  int elapsedMs = (int)((nowUs - levelStartUs) / 1000ULL);
  while (nextSpikeIndex < currentLevelCount && currentLevelDefs[nextSpikeIndex].spawnDelay <= elapsedMs) {
    const SpikeDef &s = currentLevelDefs[nextSpikeIndex];
    for (int i = 0; i < MAX_OBS; ++i) {
      if (!obstacles[i].isActive()) {
        float startX = (float)dispW + (float)s.xOffset;
        ObstacleType t;
        if (s.type == 2) t = OB_ORB;
        else if (s.type == 3) t = OB_TRIPLE_ORB;
        else if (s.type == 1) t = OB_PLATFORM;
        else if (s.type == 4) t = OB_BREAK_ORB;
        else if (s.type == 5) t = OB_COLUMN_FULL;
        else t = OB_SPIKE;
        obstacles[i].spawn(startX, (float)s.w, (float)s.h, (float)s.speed, t);
        break;
      }
    }
    nextSpikeIndex++;
  }
}

void JumpGame::checkCollisions() {
  float cubePX = cubeX;
  float cubePY = (float)groundPix - (y / (scale>0?scale:1.0f)) - cubeW;
  float cubePW = (float)cubeW;
  float cubePH = (float)cubeW;
  float cubeBottom = cubePY + cubePH;

  for (int i = 0; i < MAX_OBS; ++i) {
    if (!obstacles[i].isActive()) continue;
    float ox = obstacles[i].getX();
    float ow = obstacles[i].getW();
    float oh = obstacles[i].getH();
    float oyTop = (float)groundPix - oh;
    float ox1 = ox;
    float ox2 = ox + ow;

    if (obstacles[i].getType() == OB_SPIKE) {
      float oy1 = oyTop; float oy2 = (float)groundPix;
      if (!(cubePX + cubePW < ox1 || cubePX > ox2 || cubePY + cubePH < oy1 || cubePY > oy2)) { onCollision(); return; }
    } else if (obstacles[i].getType() == OB_ORB) {
      float oy1 = oyTop; float oy2 = oyTop + oh;
      if (!(cubePX + cubePW < ox1 || cubePX > ox2 || cubePY + cubePH < oy1 || cubePY > oy2)) {
        if (!orbYellowCollected) { maxAirJumps = 1; remainingAirJumps = maxAirJumps; airJumpsUsed = 0; orbYellowCollected = true; Serial.println("Orbe amarilla recogida: doble salto habilitado (una vez)"); Serial.printf("remainingAirJumps=%d\n", remainingAirJumps); }
        obstacles[i].deactivate();
      }
    } else if (obstacles[i].getType() == OB_TRIPLE_ORB) {
      float oy1 = oyTop; float oy2 = oyTop + oh;
      if (!(cubePX + cubePW < ox1 || cubePX > ox2 || cubePY + cubePH < oy1 || cubePY > oy2)) {
        if (!orbTripleCollected) { maxAirJumps = 2; remainingAirJumps = maxAirJumps; airJumpsUsed = 0; orbTripleCollected = true; Serial.println("Orbe triple recogida: triple salto habilitado (una vez)"); Serial.printf("remainingAirJumps=%d\n", remainingAirJumps); }
        obstacles[i].deactivate();
      }
    } else if (obstacles[i].getType() == OB_BREAK_ORB) {
      float oy1 = oyTop; float oy2 = oyTop + oh;
      if (!(cubePX + cubePW < ox1 || cubePX > ox2 || cubePY + cubePH < oy1 || cubePY > oy2)) {
        if (!redOrbCollected) { redOrbCollected = true; redOrbActive = true; Serial.println("Orbe roja recogida: puedes romper una columna"); }
        obstacles[i].deactivate();
      }
    } else if (obstacles[i].getType() == OB_COLUMN_FULL) {
      float oy1 = oyTop; float oy2 = (float)groundPix;
      if (!(cubePX + cubePW < ox1 || cubePX > ox2 || cubePY + cubePH < oy1 || cubePY > oy2)) {
        if (redOrbActive) { obstacles[i].deactivate(); redOrbActive = false; Serial.println("Columna rota con orbe roja. Efecto consumido."); }
        else { onCollision(); return; }
      }
    } else if (obstacles[i].getType() == OB_PLATFORM) {
      bool horizOverlap = !(cubePX + cubePW < ox1 || cubePX > ox2);
      bool vertOverlap = !(cubePY + cubePH < oyTop || cubePY > oyTop + oh);
      if (horizOverlap && vy <= 0.0f) {
        const float LAND_THRESHOLD = 12.0f;
        if (cubeBottom >= oyTop - LAND_THRESHOLD && cubeBottom <= oyTop + LAND_THRESHOLD) {
          float desiredCubePY = oyTop - cubePH;
          float y_game = (groundPix - desiredCubePY - (float)cubeW) * (scale>0?scale:1.0f);
          y = y_game; vy = 0.0f; onGround = true; airJumpsUsed = 0;
          if (obstacles[i].getSpeed() != 0.0f) obstacles[i].setSpeed(0.0f);
        }
      }
      if (horizOverlap && vertOverlap) {
        if (cubePX + cubePW/2.0f < ox + ow/2.0f) cubeX = ox1 - cubePW - 1.0f;
        else cubeX = ox2 + 1.0f;
        obstacles[i].setSpeed(0.0f);
      }
    }
  }

  if (!onGround) {
    if (y <= 0.0f) { y = 0.0f; vy = 0.0f; onGround = true; airJumpsUsed = 0; }
  }
}

// ---------------- Niveles ----------------
// Nivel 1
const JumpGame::SpikeDef JumpGame::level1_defs[] = {
  { 600,  SPIKE_BASE_W, SPIKE_HEIGHT, 0,   0, 140 },
  { 1400, SPIKE_BASE_W, SPIKE_HEIGHT, 0,  60, 140 },
  { 2200, SPIKE_BASE_W, SPIKE_HEIGHT, 0, 120, 140 },
  { 5200, ORB_SIZE, ORB_SIZE * 2, 2,  40, 140 },
  { 7000, SPIKE_BASE_W, SPIKE_HEIGHT, 0,  0, 140 },
  { 7000, SPIKE_BASE_W, SPIKE_HEIGHT, 0,  SPIKE_BASE_W, 140 },
  { 7000, SPIKE_BASE_W, SPIKE_HEIGHT, 0,  SPIKE_BASE_W*2, 140 },
  { 7000, SPIKE_BASE_W, SPIKE_HEIGHT, 0,  SPIKE_BASE_W*3, 140 },
  { 7000, SPIKE_BASE_W, SPIKE_HEIGHT, 0,  SPIKE_BASE_W*4, 140 },
  { 7000, SPIKE_BASE_W, SPIKE_HEIGHT, 0,  SPIKE_BASE_W*5, 140 },
  { 7000, SPIKE_BASE_W, SPIKE_HEIGHT, 0,  SPIKE_BASE_W*6, 140 }
};
const int JumpGame::level1_count = sizeof(JumpGame::level1_defs)/sizeof(JumpGame::SpikeDef);

// Nivel 2
const JumpGame::SpikeDef JumpGame::level2_defs[] = {
  { 800,  SPIKE_BASE_W, SPIKE_HEIGHT, 0,   0, 140 },
  { 1800, SPIKE_BASE_W, SPIKE_HEIGHT, 0,  0, 140 },
  { 1800, SPIKE_BASE_W, SPIKE_HEIGHT, 0,  SPIKE_BASE_W, 140 },
  { 3000, SPIKE_BASE_W, SPIKE_HEIGHT, 0,  0, 140 },
  { 3000, SPIKE_BASE_W, SPIKE_HEIGHT, 0,  SPIKE_BASE_W, 140 },
  { 4200, SPIKE_BASE_W, SPIKE_HEIGHT, 0,  0, 140 },
  { 4200, SPIKE_BASE_W, SPIKE_HEIGHT, 0,  SPIKE_BASE_W, 140 },
  { 7200, ORB_SIZE, ORB_SIZE, 3,  40, 140 },
  { 8600, 40, 140, 1,  0, 140 },
  { 11000, SPIKE_BASE_W, SPIKE_HEIGHT, 0, 0, 140 }
};
const int JumpGame::level2_count = sizeof(JumpGame::level2_defs)/sizeof(JumpGame::SpikeDef);

// Nivel 3
const JumpGame::SpikeDef JumpGame::level3_defs[] = {
  {  800, SPIKE_BASE_W, SPIKE_HEIGHT, 0,   0, 140 },
  {  800, SPIKE_BASE_W, SPIKE_HEIGHT, 0,   SPIKE_BASE_W, 140 },
  {  800, SPIKE_BASE_W, SPIKE_HEIGHT, 0,   SPIKE_BASE_W*2, 140 },
  { 2200, SPIKE_BASE_W, SPIKE_HEIGHT, 0,   0, 140 },
  { 2200, SPIKE_BASE_W, SPIKE_HEIGHT, 0,   SPIKE_BASE_W, 140 },
  { 2200, SPIKE_BASE_W, SPIKE_HEIGHT, 0,   SPIKE_BASE_W*2, 140 },
  { 3600, SPIKE_BASE_W, SPIKE_HEIGHT, 0,   0, 140 },
  { 3600, SPIKE_BASE_W, SPIKE_HEIGHT, 0,   SPIKE_BASE_W, 140 },
  { 3600, SPIKE_BASE_W, SPIKE_HEIGHT, 0,   SPIKE_BASE_W*2, 140 },
  { 4600, ORB_SIZE, ORB_SIZE, 4,  40, 140 },
  { 5200, 200, SPIKE_HEIGHT*3, 5,  0, 140 },
  { 7600, SPIKE_BASE_W, SPIKE_HEIGHT, 0,  0, 140 },
  { 7600, SPIKE_BASE_W, SPIKE_HEIGHT, 0,  SPIKE_BASE_W, 140 }
};
const int JumpGame::level3_count = sizeof(JumpGame::level3_defs)/sizeof(JumpGame::SpikeDef);

// instancia global
JumpGame game;