#include "SoundPlayer.h"
#include <Arduino.h>

#define BUZZER_LEDC_CHANNEL 0
#define BUZZER_LEDC_FREQ 2000
#define BUZZER_LEDC_RES 8

const int SoundPlayer::melody0[] = { 440, 494, 523, 587, 523, 494, 440, 0 };
const int SoundPlayer::dur0[]    = { 300, 300, 300, 450, 300, 300, 600, 600 };
const int SoundPlayer::len0 = sizeof(SoundPlayer::melody0) / sizeof(int);

const int SoundPlayer::melody1[] = { 392, 440, 392, 349, 330, 294, 330, 0 };
const int SoundPlayer::dur1[]    = { 250, 250, 250, 350, 250, 250, 500, 500 };
const int SoundPlayer::len1 = sizeof(SoundPlayer::melody1) / sizeof(int);

const int SoundPlayer::melody2[] = { 523, 587, 659, 587, 523, 659, 587, 523, 0 };
const int SoundPlayer::dur2[]    = { 180, 180, 240, 180, 180, 240, 180, 360, 360 };
const int SoundPlayer::len2 = sizeof(SoundPlayer::melody2) / sizeof(int);

SoundPlayer::SoundPlayer() : playing(false), level(-1), noteIndex(0), noteEndTick(0) {}

void SoundPlayer::begin() {
  ledcSetup(BUZZER_LEDC_CHANNEL, BUZZER_LEDC_FREQ, BUZZER_LEDC_RES);
  ledcAttachPin(BUZZER_PIN, BUZZER_LEDC_CHANNEL);
  ledcWriteTone(BUZZER_LEDC_CHANNEL, 0);
}

void SoundPlayer::start(int lvl) {
  level = lvl; playing = true; noteIndex = 0; noteEndTick = 0;
}

void SoundPlayer::stop() {
  playing = false; ledcWriteTone(BUZZER_LEDC_CHANNEL, 0);
}

void SoundPlayer::poll() {
  if (!playing) return;
  TickType_t now = xTaskGetTickCount();
  const int *melody; const int *dur; int len;
  getMelody(level, &melody, &dur, &len);
  if (len == 0) { ledcWriteTone(BUZZER_LEDC_CHANNEL, 0); return; }
  if (noteIndex >= len) noteIndex = 0;
  if (noteEndTick == 0 || now >= noteEndTick) {
    int freq = melody[noteIndex]; int d = dur[noteIndex];
    if (freq <= 0) ledcWriteTone(BUZZER_LEDC_CHANNEL, 0);
    else ledcWriteTone(BUZZER_LEDC_CHANNEL, freq);
    noteEndTick = now + pdMS_TO_TICKS(d);
    noteIndex++;
  }
}

void SoundPlayer::getMelody(int lvl, const int **m, const int **d, int *lenOut) {
  if (lvl == 0) { *m = melody0; *d = dur0; *lenOut = len0; }
  else if (lvl == 1) { *m = melody1; *d = dur1; *lenOut = len1; }
  else if (lvl == 2) { *m = melody2; *d = dur2; *lenOut = len2; }
  else { *m = melody0; *d = dur0; *lenOut = len0; }
}