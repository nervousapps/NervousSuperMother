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
        states[0] = true;
      } else {
        states[0] = false;
      }
      if (states[0] != statesPrevious[0]) {
        if (callbacks[0] != nullptr) {
          callbacks[0](typeIndex, states[0]);
        }
      }
      statesPrevious[0] = states[0];
    }
  }

  void setHandler(byte typeIndex, SwitchChangeCallback fptr) {
    (void)typeIndex;
    callbacks[0] = fptr;
  }

  void reset() override {
    states[0] = false;
    statesPrevious[0] = false;
  }

  int getValue(byte typeIndex) override {
    (void)typeIndex;
    return states[0];
  }
};

#endif
