#ifndef SwitchReader_h
#define SwitchReader_h

#include "HardwareControls.h"
#include "InputScanner.h"
#include "InputTypes.h"

class SwitchReader : public InputScanner {
private:
  static constexpr int DEADZONE = 100;

  bool *states;
  bool *statesPrevious;
  SwitchChangeCallback *callbacks;
  byte count;

public:
  SwitchReader() : count(1) {
    states = new bool[1];
    statesPrevious = new bool[1];
    callbacks = new SwitchChangeCallback[1];
    for (byte i = 0; i < 1; i++) {
      states[i] = false;
      statesPrevious[i] = false;
      callbacks[i] = nullptr;
    }
  }

  SwitchReader(byte switchCount) : count(switchCount) {
    states = new bool[switchCount];
    statesPrevious = new bool[switchCount];
    callbacks = new SwitchChangeCallback[switchCount];
    for (byte i = 0; i < switchCount; i++) {
      states[i] = false;
      statesPrevious[i] = false;
      callbacks[i] = nullptr;
    }
  }

  ~SwitchReader() {
    delete[] states;
    delete[] statesPrevious;
    delete[] callbacks;
  }

  void read(byte typeIndex) override {
    analog_controls[typeIndex].update();
    if (analog_controls[typeIndex].hasChanged()) {
      int val = analog_controls[typeIndex].getValue();
      if (val > DEADZONE) {
        states[typeIndex] = true;
      } else {
        states[typeIndex] = false;
      }
      if (states[typeIndex] != statesPrevious[typeIndex]) {
        if (callbacks[typeIndex] != nullptr) {
          callbacks[typeIndex](typeIndex, states[typeIndex]);
        }
      }
      statesPrevious[typeIndex] = states[typeIndex];
    }
  }

  void setHandler(byte typeIndex, SwitchChangeCallback fptr) {
    if (typeIndex >= count)
      return;
    callbacks[typeIndex] = fptr;
  }

  void reset() override {
    for (byte i = 0; i < count; i++) {
      states[i] = false;
      statesPrevious[i] = false;
    }
  }

  int getValue(byte typeIndex) override {
    if (typeIndex >= count)
      return 0;
    return states[typeIndex];
  }
};

#endif
