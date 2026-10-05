#ifndef CVReader_h
#define CVReader_h

#include "HardwareControls.h"
#include "InputScanner.h"
#include "InputTypes.h"
#include <ResponsiveAnalogRead.h>

class CVReader : public InputScanner {
private:
  static constexpr int HYSTERESIS_LSB = 4;

  unsigned int *values;
  unsigned int *valuesPrevious;
  CVChangeCallback *callbacks;
  byte count;
  ResponsiveAnalogRead *controls;

public:
  CVReader() : count(CV_PINS), controls(nullptr) {
    values = new unsigned int[CV_PINS];
    valuesPrevious = new unsigned int[CV_PINS];
    callbacks = new CVChangeCallback[CV_PINS];
    for (byte i = 0; i < CV_PINS; i++) {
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

  void init(ResponsiveAnalogRead *controls) {
    this->controls = controls;
  }

  void read(byte typeIndex) override {
    if (typeIndex >= count || controls == nullptr)
      return;
    controls[typeIndex].update();
    if (controls[typeIndex].hasChanged()) {
      int value = controls[typeIndex].getValue();
      if (abs((int)value - (int)values[typeIndex]) > HYSTERESIS_LSB) {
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