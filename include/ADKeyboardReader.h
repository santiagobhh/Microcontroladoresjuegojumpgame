#ifndef ADKEYBOARDREADER_H
#define ADKEYBOARDREADER_H

#include <Arduino.h>

struct KeyEvent { uint8_t index; bool pressed; };

class ADKeyboardReader {
public:
  ADKeyboardReader(int pin);
  void begin();
  void poll();
private:
  int adcPin;
  int lastStableKey;
  int lastObservedKey;
  TickType_t lastChangeTick;
  static const int ANALOG_THRESHOLDS[];
  static const int NUM_THRESH;
  static const int NO_KEY = 7;
  int decodeKey(int v);
  void publishKey(uint8_t k);
};

#endif // ADKEYBOARDREADER_H