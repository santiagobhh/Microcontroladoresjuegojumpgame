#include "ADKeyboardReader.h"
#include <Arduino.h>


extern QueueHandle_t keyQueue;

const int ADKeyboardReader::ANALOG_THRESHOLDS[] = {300, 800, 1400, 2000, 2600, 3200};
const int ADKeyboardReader::NUM_THRESH = sizeof(ADKeyboardReader::ANALOG_THRESHOLDS)/sizeof(int);

ADKeyboardReader::ADKeyboardReader(int pin)
  : adcPin(pin), lastStableKey(NO_KEY), lastObservedKey(NO_KEY), lastChangeTick(0) {}

void ADKeyboardReader::begin() {
  analogReadResolution(12);
  pinMode(adcPin, INPUT);
}

int ADKeyboardReader::decodeKey(int v) {
  for (size_t i = 0; i < NUM_THRESH; ++i) if (v < ANALOG_THRESHOLDS[i]) return (int)i;
  return NO_KEY;
}

void ADKeyboardReader::publishKey(uint8_t k) {
  if (!keyQueue) return;
  KeyEvent ev; ev.index = k; ev.pressed = true;
  xQueueSend(keyQueue, &ev, 0);
}

void ADKeyboardReader::poll() {
  int raw = analogRead(adcPin);
  int key = decodeKey(raw);
  TickType_t now = xTaskGetTickCount();
  if (key != lastStableKey) {
    if (lastChangeTick == 0) { lastChangeTick = now; lastObservedKey = key; }
    else {
      if (key == lastObservedKey && (now - lastChangeTick) >= pdMS_TO_TICKS(60)) {
        if (lastStableKey == NO_KEY && key != NO_KEY) publishKey(key);
        lastStableKey = key; lastChangeTick = 0;
      } else if (key != lastObservedKey) { lastObservedKey = key; lastChangeTick = now; }
    }
  } else { lastChangeTick = 0; lastObservedKey = key; }
}