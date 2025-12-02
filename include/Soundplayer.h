#ifndef SOUNDPLAYER_H
#define SOUNDPLAYER_H

#include <Arduino.h>

class SoundPlayer {
public:
  SoundPlayer();
  void begin();
  void start(int lvl);
  void stop();
  void poll();
private:
  bool playing;
  int level;
  int noteIndex;
  TickType_t noteEndTick;

  static const int melody0[];
  static const int dur0[];
  static const int len0;
  static const int melody1[];
  static const int dur1[];
  static const int len1;
  static const int melody2[];
  static const int dur2[];
  static const int len2;

  void getMelody(int lvl, const int **m, const int **d, int *lenOut);
};

#endif // SOUNDPLAYER_H