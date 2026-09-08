#ifndef EncoderReader_h
#define EncoderReader_h

#include "HardwareControls.h"
#include "InputScanner.h"
#include "InputTypes.h"

class EncoderReader : public InputScanner {
private:
  static constexpr long DEADZONE = 2;

  long *values;
  long *valuesPrevious;
  EncoderChangeCallback *callbacks;
  long *maxValues;
  byte count;

public:
  EncoderReader() : count(1) {
    values = new long[1];
    valuesPrevious = new long[1];
    callbacks = new EncoderChangeCallback[1];
    maxValues = new long[1];
    for (byte i = 0; i < 1; i++) {
      values[i] = 0;
      valuesPrevious[i] = -999;
      callbacks[i] = nullptr;
      maxValues[i] = 0;
    }
  }

  EncoderReader(byte encoderCount) : count(encoderCount) {
    values = new long[encoderCount];
    valuesPrevious = new long[encoderCount];
    callbacks = new EncoderChangeCallback[encoderCount];
    maxValues = new long[encoderCount];
    for (byte i = 0; i < encoderCount; i++) {
      values[i] = 0;
      valuesPrevious[i] = -999;
      callbacks[i] = nullptr;
      maxValues[i] = 0;
    }
  }

  ~EncoderReader() {
    delete[] values;
    delete[] valuesPrevious;
    delete[] callbacks;
    delete[] maxValues;
  }

  void read(byte typeIndex) override {
    long encVal = encoders_knob[typeIndex].read();
    values[0] = encVal;

    if (maxValues[0] < 0) {
      if (values[0] < maxValues[0] - DEADZONE) {
        values[0] = 0;
        encoders_knob[typeIndex].write(0);
      }
      if (values[0] > DEADZONE) {
        values[0] = maxValues[0];
        encoders_knob[typeIndex].write(maxValues[0]);
      }
    } else {
      if (values[0] > maxValues[0] + DEADZONE) {
        values[0] = 0;
        encoders_knob[typeIndex].write(0);
      }
      if (values[0] < -DEADZONE) {
        values[0] = maxValues[0];
        encoders_knob[typeIndex].write(maxValues[0]);
      }
    }

    if (values[0] % 4 == 0 && values[0] != valuesPrevious[0]) {
      valuesPrevious[0] = values[0];
      if (callbacks[0] != nullptr) {
        callbacks[0](typeIndex, abs(values[0]) / 4);
      }
    }
  }

  void setHandler(byte typeIndex, EncoderChangeCallback fptr) {
    (void)typeIndex;
    callbacks[0] = fptr;
  }

  void setMaxValue(byte typeIndex, long encoderMax) {
    (void)typeIndex;
    maxValues[0] = encoderMax * 4;
  }

  void setValue(byte typeIndex, long encoderValue) {
    (void)typeIndex;
    if (maxValues[0] < 0) {
      encoders_knob[typeIndex].write(-(encoderValue * 4));
    } else {
      encoders_knob[typeIndex].write(encoderValue * 4);
    }
  }

  void reset() override {
    values[0] = 0;
    valuesPrevious[0] = -999;
    callbacks[0] = nullptr;
    maxValues[0] = 0;
  }

  int getValue(byte typeIndex) override {
    (void)typeIndex;
    long v = values[0];
    values[0] = 0;
    return v;
  }
};

#endif
