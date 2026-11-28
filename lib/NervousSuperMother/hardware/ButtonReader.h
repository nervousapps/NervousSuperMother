#ifndef ButtonReader_h
#define ButtonReader_h

#include "HardwareControls.h"
#include "InputScanner.h"
#include "InputTypes.h"
#include <Bounce.h>
#include <elapsedMillis.h>

class ButtonReader : public InputScanner {
private:
  static constexpr unsigned long DOUBLE_PRESS_TIME_MAX = 300;
  static constexpr unsigned long SHORT_PRESS_TIME_MIN = 30; // Bounce debounces at 5ms, so quick taps still register
  static constexpr unsigned long SHORT_PRESS_TIME_MAX = 500;
  static constexpr unsigned long LONG_PRESS_TIME = 800;

  bool *buttons;
  bool *pushed;
  bool *previousPress;
  bool *doublePressFired;
  PressCallback *pressCallbacks;
  LongPressCallback *longPressCallbacks;
  DoublePressCallback *doublePressCallbacks;
  elapsedMillis *pressTime;
  byte count;
  Bounce *bounceButtons;

public:
  ButtonReader() : count(BUTTON_PINS), bounceButtons(nullptr) {
    buttons = new bool[BUTTON_PINS];
    pushed = new bool[BUTTON_PINS];
    previousPress = new bool[BUTTON_PINS];
    doublePressFired = new bool[BUTTON_PINS];
    pressCallbacks = new PressCallback[BUTTON_PINS];
    longPressCallbacks = new LongPressCallback[BUTTON_PINS];
    doublePressCallbacks = new DoublePressCallback[BUTTON_PINS];
    pressTime = new elapsedMillis[BUTTON_PINS];
    for (byte i = 0; i < BUTTON_PINS; i++) {
      buttons[i] = true;
      pushed[i] = false;
      previousPress[i] = false;
      doublePressFired[i] = false;
      pressCallbacks[i] = nullptr;
      longPressCallbacks[i] = nullptr;
      doublePressCallbacks[i] = nullptr;
      pressTime[i] = 0;
    }
  }

  ~ButtonReader() {
    delete[] buttons;
    delete[] pushed;
    delete[] previousPress;
    delete[] doublePressFired;
    delete[] pressCallbacks;
    delete[] longPressCallbacks;
    delete[] doublePressCallbacks;
    delete[] pressTime;
  }

  void init(Bounce *buttons) {
    this->bounceButtons = buttons;
  }

  void read(byte typeIndex) override {
    if (typeIndex >= count || bounceButtons == nullptr)
      return;
    if (pressCallbacks[typeIndex] != nullptr || doublePressCallbacks[typeIndex] != nullptr ||
        longPressCallbacks[typeIndex] != nullptr) {
      bounceButtons[typeIndex].update();

      if (bounceButtons[typeIndex].fallingEdge()) {
        pushed[typeIndex] = true;
        if (previousPress[typeIndex] && pressTime[typeIndex] <= DOUBLE_PRESS_TIME_MAX) {
          if (doublePressCallbacks[typeIndex] != nullptr) {
            doublePressFired[typeIndex] = true;
            doublePressCallbacks[typeIndex](typeIndex);
          }
        }
        pressTime[typeIndex] = 0;
        previousPress[typeIndex] = true;
      }

      if (bounceButtons[typeIndex].risingEdge()) {
        if (!doublePressFired[typeIndex] && pressTime[typeIndex] > SHORT_PRESS_TIME_MIN &&
            pressTime[typeIndex] < SHORT_PRESS_TIME_MAX) {
          if (pressCallbacks[typeIndex] != nullptr) {
            pressCallbacks[typeIndex](typeIndex);
          }
        }
        pushed[typeIndex] = false;
        doublePressFired[typeIndex] = false;
      }

      if (pressTime[typeIndex] >= LONG_PRESS_TIME && pushed[typeIndex]) {
        if (longPressCallbacks[typeIndex] != nullptr) {
          longPressCallbacks[typeIndex](typeIndex);
        }
        pushed[typeIndex] = false;
      }
    }
  }

  void setPressHandler(byte typeIndex, PressCallback fptr) {
    if (typeIndex >= count)
      return;
    pressCallbacks[typeIndex] = fptr;
  }

  void setDoublePressHandler(byte typeIndex, DoublePressCallback fptr) {
    if (typeIndex >= count)
      return;
    doublePressCallbacks[typeIndex] = fptr;
  }

  void setLongPressHandler(byte typeIndex, LongPressCallback fptr) {
    if (typeIndex >= count)
      return;
    longPressCallbacks[typeIndex] = fptr;
  }

  void reset() override {
    for (byte i = 0; i < count; i++) {
      buttons[i] = true;
      pushed[i] = false;
      previousPress[i] = false;
      doublePressFired[i] = false;
      pressCallbacks[i] = nullptr;
      longPressCallbacks[i] = nullptr;
      doublePressCallbacks[i] = nullptr;
      pressTime[i] = 0;
    }
  }

  int getValue(byte typeIndex) override {
    if (typeIndex >= count)
      return 0;
    return !buttons[typeIndex];
  }
};

#endif