#ifndef EncoderReader_h
#define EncoderReader_h

#include "HardwareControls.h"
#include "InputScanner.h"
#include "InputTypes.h"
#include <Encoder.h>

class EncoderReader : public InputScanner {
private:
  static constexpr long DEADZONE = 2;

  long *values;
  long *valuesPrevious;
  EncoderChangeCallback *callbacks;
  long *maxValues;
  byte count;
  Encoder *encoders;

public:
  EncoderReader() : count(NB_ENCODER), encoders(nullptr) {
    values = new long[NB_ENCODER];
    valuesPrevious = new long[NB_ENCODER];
    callbacks = new EncoderChangeCallback[NB_ENCODER];
    maxValues = new long[NB_ENCODER];
    for (byte i = 0; i < NB_ENCODER; i++) {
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

  void init(Encoder *encoders) {
    this->encoders = encoders;
  }

  void read(byte typeIndex) override {
    if (typeIndex >= count || encoders == nullptr)
      return;
    long encVal = encoders[typeIndex].read();
    values[typeIndex] = encVal;

    if (maxValues[typeIndex] < 0) {
      if (values[typeIndex] < maxValues[typeIndex] - DEADZONE) {
        values[typeIndex] = 0;
        encoders[typeIndex].write(0);
      }
      if (values[typeIndex] > DEADZONE) {
        values[typeIndex] = maxValues[typeIndex];
        encoders[typeIndex].write(maxValues[typeIndex]);
      }
    } else {
      if (values[typeIndex] > maxValues[typeIndex] + DEADZONE) {
        values[typeIndex] = 0;
        encoders[typeIndex].write(0);
      }
      if (values[typeIndex] < -DEADZONE) {
        values[typeIndex] = maxValues[typeIndex];
        encoders[typeIndex].write(maxValues[typeIndex]);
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
      encoders[typeIndex].write(-(encoderValue * 4));
    } else {
      encoders[typeIndex].write(encoderValue * 4);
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