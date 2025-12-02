#ifndef GAME_H
#define GAME_H

#include <Arduino.h>

enum ObstacleType { OB_SPIKE, OB_ORB, OB_TRIPLE_ORB, OB_PLATFORM, OB_BREAK_ORB, OB_COLUMN_FULL };

class Obstacle {
public:
  Obstacle();
  void spawn(float px, float pw, float ph, float sp, ObstacleType t = OB_SPIKE);
  void update(float dt);
  bool isActive() const;
  float getX() const;
  float getW() const;
  float getH() const;
  float getSpeed() const;
  ObstacleType getType() const;
  void deactivate();
  void setX(float nx);
  void setSpeed(float s);
private:
  float x, w, h, speed;
  bool active;
  ObstacleType type;
};

enum GameState { MAIN_MENU, RUNNING, GAME_OVER, LEVEL_COMPLETE };

class JumpGame {
public:
  JumpGame();

  void setDisplaySize(int w, int h);
  void reset();
  void update(float dt);
  void tryJump();

  // Menús
  void mainMenuLeft();
  void mainMenuRight();
  void mainMenuConfirm();
  void menuLeft();
  void menuRight();
  void menuConfirm();

  void onCollision();
  void completeLevel();

  // Level defs loader
  struct SpikeDef { int spawnDelay; int w; int h; int type; int xOffset; int speed; };
  void loadLevelDefs(const SpikeDef* defs, int count);

  // getters
  float getY() const;
  float getVY() const;
  bool isOnGround() const;
  float getCubeX() const;
  int getCubeW() const;
  int getGroundPix() const;
  Obstacle* getObstacles();
  int getMaxObs() const;
  GameState getState() const;
  int getMenuSelMain() const;
  int getMenuSelGameOver() const;
  int getCurrentLevel() const;
  int getMaxAirJumps() const;
  int getRemainingAirJumps() const;

  // level declarations 
  static const SpikeDef level1_defs[];
  static const int level1_count;
  static const SpikeDef level2_defs[];
  static const int level2_count;
  static const SpikeDef level3_defs[];
  static const int level3_count;

private:
  static const int MAX_OBS = 128;
  float y, vy;
  bool onGround;
  int cubeW;
  float cubeX;
  int dispW, dispH, groundPix;
  float scale;
  Obstacle obstacles[MAX_OBS];
  uint64_t levelStartUs;
  GameState state;
  int menuSelMain;
  int menuSelGameOver;
  int currentLevel;
  int nextSpikeIndex;
  const SpikeDef* currentLevelDefs;
  int currentLevelCount;

  int maxAirJumps;
  int airJumpsUsed;
  int remainingAirJumps;

  bool orbYellowCollected;
  bool orbTripleCollected;
  bool redOrbCollected;
  bool redOrbActive;

  void spawnFromLevel();
  void checkCollisions();
};

// instancia global 
extern JumpGame game;

#endif // GAME_H