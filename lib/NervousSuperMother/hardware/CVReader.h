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
  CVReader() : count(CV_PINS) {
    values = new unsigned int[CV_PINS];
    valuesPrevious = new unsigned int[CV_PINS];
    callbacks = new CVChangeCallback[CV_PINS];
    for (byte i = 0; i < CV_PINS; i++) {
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
    if (typeIndex >= count)
      return;
    cv_controls[typeIndex].update();
    if (cv_controls[typeIndex].hasChanged()) {
      int value = cv_controls[typeIndex].getValue();
      if (value < DEADZONE_THRESHOLD) {
        values[typeIndex] = value;
      }
      if (values[typeIndex] != valuesPrevious[typeIndex]) {
        if (callbacks[typeIndex] != nullptr) {
          callbacks[typeIndex](typeIndex, values[typeIndex],
                       values[typeIndex] - valuesPrevious[typeIndex]);
        }
      }
      valuesPrevious[typeIndex] = values[typeIndex];
    }
  }

  void setHandler(byte typeIndex, CVChangeCallback fptr) {
    if (typeIndex >= count)
      return;
    callbacks[typeIndex] = fptr;
  }

  void reset() override {
    for (byte i = 0; i < count; i++) {
      values[i] = 0;
      valuesPrevious[i] = 0;
    }
  }

  int getValue(byte typeIndex) override {
    if (typeIndex >= count)
      return 0;
    return values[typeIndex];
  }
};

#endif
