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
  ButtonReader() : count(1) {
    buttons = new bool[1];
    pushed = new bool[1];
    pressCallbacks = new PressCallback[1];
    longPressCallbacks = new LongPressCallback[1];
    doublePressCallbacks = new DoublePressCallback[1];
    pressTime = new elapsedMillis[1];
    for (byte i = 0; i < 1; i++) {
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
    if (pressCallbacks[0] != nullptr || doublePressCallbacks[0] != nullptr ||
        longPressCallbacks[0] != nullptr) {
      digital_button[typeIndex].update();

      if (digital_button[typeIndex].fallingEdge()) {
        pushed[0] = true;
        if (pressTime[0] <= DOUBLE_PRESS_TIME_MAX) {
          if (doublePressCallbacks[0] != nullptr) {
            doublePressCallbacks[0](typeIndex);
          }
        }
        pressTime[0] = 0;
      }

      if (digital_button[typeIndex].risingEdge()) {
        if (pressTime[0] > SHORT_PRESS_TIME_MIN &&
            pressTime[0] < SHORT_PRESS_TIME_MAX) {
          if (pressCallbacks[0] != nullptr) {
            pressCallbacks[0](typeIndex);
          }
        }
        pushed[0] = false;
      }

      if (pressTime[0] >= LONG_PRESS_TIME && pushed[0]) {
        if (longPressCallbacks[0] != nullptr) {
          longPressCallbacks[0](typeIndex);
        }
        pushed[0] = false;
      }
    }
  }

  void setHandlers(byte typeIndex, PressCallback press, DoublePressCallback dblPress,
                   LongPressCallback longPress) {
    (void)typeIndex;
    pressCallbacks[0] = press;
    doublePressCallbacks[0] = dblPress;
    longPressCallbacks[0] = longPress;
  }

  void setPressHandler(byte typeIndex, PressCallback fptr) {
    (void)typeIndex;
    pressCallbacks[0] = fptr;
  }

  void setDoublePressHandler(byte typeIndex, DoublePressCallback fptr) {
    (void)typeIndex;
    doublePressCallbacks[0] = fptr;
  }

  void setLongPressHandler(byte typeIndex, LongPressCallback fptr) {
    (void)typeIndex;
    longPressCallbacks[0] = fptr;
  }

  void reset() override {
    buttons[0] = true;
    pushed[0] = false;
    pressCallbacks[0] = nullptr;
    longPressCallbacks[0] = nullptr;
    doublePressCallbacks[0] = nullptr;
    pressTime[0] = 0;
  }

  int getValue(byte typeIndex) override {
    (void)typeIndex;
    return !buttons[0];
  }
};

#endif
