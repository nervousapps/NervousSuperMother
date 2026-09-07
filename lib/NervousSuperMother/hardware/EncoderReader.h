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
    values[typeIndex] = encoders_knob[typeIndex].read();

    if (maxValues[typeIndex] < 0) {
      if (values[typeIndex] < maxValues[typeIndex] - DEADZONE) {
        values[typeIndex] = 0;
        encoders_knob[typeIndex].write(0);
      }
      if (values[typeIndex] > DEADZONE) {
        values[typeIndex] = maxValues[typeIndex];
        encoders_knob[typeIndex].write(maxValues[typeIndex]);
      }
    } else {
      if (values[typeIndex] > maxValues[typeIndex] + DEADZONE) {
        values[typeIndex] = 0;
        encoders_knob[typeIndex].write(0);
      }
      if (values[typeIndex] < -DEADZONE) {
        values[typeIndex] = maxValues[typeIndex];
        encoders_knob[typeIndex].write(maxValues[typeIndex]);
      }
    }

    if (values[typeIndex] % 4 == 0 && values[typeIndex] != valuesPrevious[typeIndex]) {
      valuesPrevious[typeIndex] = values[typeIndex];
      if (callbacks[typeIndex] != nullptr) {
        callbacks[typeIndex](typeIndex, abs(values[typeIndex]) / 4);
      }
    }
  }

  void setHandler(byte typeIndex, EncoderChangeCallback fptr) {
    if (typeIndex >= count)
      return;
    callbacks[typeIndex] = fptr;
  }

  void setMaxValue(byte typeIndex, long encoderMax) {
    if (typeIndex >= count)
      return;
    maxValues[typeIndex] = encoderMax * 4;
  }

  void setValue(byte typeIndex, long encoderValue) {
    if (typeIndex >= count)
      return;
    if (maxValues[typeIndex] < 0) {
      encoders_knob[typeIndex].write(-(encoderValue * 4));
    } else {
      encoders_knob[typeIndex].write(encoderValue * 4);
    }
  }

  void reset() override {
    for (byte i = 0; i < count; i++) {
      values[i] = 0;
      valuesPrevious[i] = -999;
      callbacks[i] = nullptr;
      maxValues[i] = 0;
    }
  }

  int getValue(byte typeIndex) override {
    if (typeIndex >= count)
      return 0;
    long v = values[typeIndex];
    values[typeIndex] = 0;
    return v;
  }
};

#endif
