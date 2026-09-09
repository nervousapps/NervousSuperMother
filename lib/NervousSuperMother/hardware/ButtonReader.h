#ifndef ButtonReader_h
#define ButtonReader_h

#include "HardwareControls.h"
#include "InputScanner.h"
#include "InputTypes.h"
#include <elapsedMillis.h>

class ButtonReader : public InputScanner {
private:
  static constexpr unsigned long DOUBLE_PRESS_TIME_MAX = 400;
  static constexpr unsigned long SHORT_PRESS_TIME_MIN = 150;
  static constexpr unsigned long SHORT_PRESS_TIME_MAX = 500;
  static constexpr unsigned long LONG_PRESS_TIME = 800;

  bool *buttons;
  bool *pushed;
  PressCallback *pressCallbacks;
  LongPressCallback *longPressCallbacks;
  DoublePressCallback *doublePressCallbacks;
  elapsedMillis *pressTime;
  byte count;

public:
  ButtonReader() : count(BUTTON_PINS) {
    buttons = new bool[BUTTON_PINS];
    pushed = new bool[BUTTON_PINS];
    pressCallbacks = new PressCallback[BUTTON_PINS];
    longPressCallbacks = new LongPressCallback[BUTTON_PINS];
    doublePressCallbacks = new DoublePressCallback[BUTTON_PINS];
    pressTime = new elapsedMillis[BUTTON_PINS];
    for (byte i = 0; i < BUTTON_PINS; i++) {
      buttons[i] = true;
      pushed[i] = false;
      pressCallbacks[i] = nullptr;
      longPressCallbacks[i] = nullptr;
      doublePressCallbacks[i] = nullptr;
      pressTime[i] = 0;
    }
  }

  ButtonReader(byte buttonCount) : count(buttonCount) {
    buttons = new bool[buttonCount];
    pushed = new bool[buttonCount];
    pressCallbacks = new PressCallback[buttonCount];
    longPressCallbacks = new LongPressCallback[buttonCount];
    doublePressCallbacks = new DoublePressCallback[buttonCount];
    pressTime = new elapsedMillis[buttonCount];
    for (byte i = 0; i < buttonCount; i++) {
      buttons[i] = true;
      pushed[i] = false;
      pressCallbacks[i] = nullptr;
      longPressCallbacks[i] = nullptr;
      doublePressCallbacks[i] = nullptr;
      pressTime[i] = 0;
    }
  }

  ~ButtonReader() {
    delete[] buttons;
    delete[] pushed;
    delete[] pressCallbacks;
    delete[] longPressCallbacks;
    delete[] doublePressCallbacks;
    delete[] pressTime;
  }

  void read(byte typeIndex) override {
    if (typeIndex >= count)
      return;
    if (pressCallbacks[typeIndex] != nullptr || doublePressCallbacks[typeIndex] != nullptr ||
        longPressCallbacks[typeIndex] != nullptr) {
      digital_button[typeIndex].update();

      if (digital_button[typeIndex].fallingEdge()) {
        pushed[typeIndex] = true;
        if (pressTime[typeIndex] <= DOUBLE_PRESS_TIME_MAX) {
          if (doublePressCallbacks[typeIndex] != nullptr) {
            doublePressCallbacks[typeIndex](typeIndex);
          }
        }
        pressTime[typeIndex] = 0;
      }

      if (digital_button[typeIndex].risingEdge()) {
        if (pressTime[typeIndex] > SHORT_PRESS_TIME_MIN &&
            pressTime[typeIndex] < SHORT_PRESS_TIME_MAX) {
          if (pressCallbacks[typeIndex] != nullptr) {
            pressCallbacks[typeIndex](typeIndex);
          }
        }
        pushed[typeIndex] = false;
      }

      if (pressTime[typeIndex] >= LONG_PRESS_TIME && pushed[typeIndex]) {
        if (longPressCallbacks[typeIndex] != nullptr) {
          longPressCallbacks[typeIndex](typeIndex);
        }
        pushed[typeIndex] = false;
      }
    }
  }

  void setHandlers(byte typeIndex, PressCallback press, DoublePressCallback dblPress,
                   LongPressCallback longPress) {
    if (typeIndex >= count)
      return;
    pressCallbacks[typeIndex] = press;
    doublePressCallbacks[typeIndex] = dblPress;
    longPressCallbacks[typeIndex] = longPress;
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
