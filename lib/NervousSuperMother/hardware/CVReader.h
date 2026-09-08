#ifndef CVReader_h
#define CVReader_h

#include "HardwareControls.h"
#include "InputScanner.h"
#include "InputTypes.h"

class CVReader : public InputScanner {
private:
  static constexpr int DEADZONE_THRESHOLD = 940;

  unsigned int *values;
  unsigned int *valuesPrevious;
  CVChangeCallback *callbacks;
  byte count;

public:
  CVReader() : count(1) {
    values = new unsigned int[1];
    valuesPrevious = new unsigned int[1];
    callbacks = new CVChangeCallback[1];
    for (byte i = 0; i < 1; i++) {
      values[i] = 0;
      valuesPrevious[i] = 0;
      callbacks[i] = nullptr;
    }
  }

  CVReader(byte cvCount) : count(cvCount) {
    values = new unsigned int[cvCount];
    valuesPrevious = new unsigned int[cvCount];
    callbacks = new CVChangeCallback[cvCount];
    for (byte i = 0; i < cvCount; i++) {
      values[i] = 0;
      valuesPrevious[i] = 0;
      callbacks[i] = nullptr;
    }
  }

  ~CVReader() {
    delete[] values;
    delete[] valuesPrevious;
    delete[] callbacks;
  }

  void read(byte typeIndex) override {
    cv_controls[typeIndex].update();
    if (cv_controls[typeIndex].hasChanged()) {
      int value = cv_controls[typeIndex].getValue();
      if (value < DEADZONE_THRESHOLD) {
        values[0] = value;
      }
      if (values[0] != valuesPrevious[0]) {
        if (callbacks[0] != nullptr) {
          callbacks[0](typeIndex, values[0],
                       values[0] - valuesPrevious[0]);
        }
      }
      valuesPrevious[0] = values[0];
    }
  }

  void setHandler(byte typeIndex, CVChangeCallback fptr) {
    (void)typeIndex;
    callbacks[0] = fptr;
  }

  void reset() override {
    values[0] = 0;
    valuesPrevious[0] = 0;
  }

  int getValue(byte typeIndex) override {
    (void)typeIndex;
    return values[0];
  }
};

#endif
