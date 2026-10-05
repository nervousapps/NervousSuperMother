#ifndef MuxReader_h
#define MuxReader_h

#include "HardwareControls.h"
#include "InputScanner.h"
#include "InputTypes.h"
#include <ResponsiveAnalogRead.h>

class MuxReader : public InputScanner {
private:
  static constexpr int HYSTERESIS = 7;
  static constexpr int BIT_SHIFT = 3;
  static constexpr unsigned long INTERVAL_US = 1000;

  unsigned int *values;
  unsigned int *valuesPrevious;
  int *rawValues;
  MuxControlChangeCallback *callbacks;
  byte muxInput;
  unsigned long clockMux;
  byte count;
  ResponsiveAnalogRead *muxRead;

  void selectChannel(byte channel) {
    digitalWrite(MS0, channel & B0001);
    digitalWrite(MS1, channel & B0010);
    digitalWrite(MS2, channel & B0100);
    digitalWrite(MS3, channel & B1000);
  }

  void readChannel(byte typeIndex) {
    if (muxRead == nullptr)
      return;
    muxRead->update();
    if (muxRead->hasChanged()) {
      int muxReadVal = muxRead->getValue();
      if (muxReadVal > (rawValues[typeIndex] + HYSTERESIS) ||
          muxReadVal < (rawValues[typeIndex] - HYSTERESIS)) {
        rawValues[typeIndex] = muxReadVal;
        muxReadVal = (muxReadVal >> BIT_SHIFT);
        values[typeIndex] = muxReadVal;
        if (values[typeIndex] != valuesPrevious[typeIndex]) {
          if (callbacks[typeIndex] != nullptr) {
            callbacks[typeIndex](typeIndex, values[typeIndex],
                                 values[typeIndex] - valuesPrevious[typeIndex]);
          }
        }
        valuesPrevious[typeIndex] = values[typeIndex];
      }
    }
  }

public:
  MuxReader() : muxInput(0), clockMux(0), count(MnumControls), muxRead(nullptr) {
    values = new unsigned int[MnumControls];
    valuesPrevious = new unsigned int[MnumControls];
    rawValues = new int[MnumControls]();
    callbacks = new MuxControlChangeCallback[MnumControls];
    for (byte i = 0; i < MnumControls; i++) {
      values[i] = 0;
      valuesPrevious[i] = 0;
      callbacks[i] = nullptr;
    }
    selectChannel(0);
  }

  ~MuxReader() {
    delete[] values;
    delete[] valuesPrevious;
    delete[] rawValues;
    delete[] callbacks;
  }

  void init(ResponsiveAnalogRead *muxRead) {
    this->muxRead = muxRead;
  }

  void read(byte typeIndex) override {
    if (typeIndex >= count || muxRead == nullptr)
      return;
    // Select channel then read — callers using scan() benefit from 1ms
    // settling via pre-selection; direct read() relies on hysteresis + smoothing.
    selectChannel(typeIndex);
    readChannel(typeIndex);
  }

  void scan() {
    if (muxRead == nullptr)
      return;
    unsigned long now = micros();
    if (now - clockMux >= INTERVAL_US) {
      clockMux = now;
      // Read the channel that was pre-selected at the end of the previous scan
      readChannel(muxInput);
      muxInput++;
      if (muxInput >= count)
        muxInput = 0;
      // Pre-select next channel so it has INTERVAL_US to settle
      selectChannel(muxInput);
    }
  }

  void setHandler(byte typeIndex, MuxControlChangeCallback fptr) {
    if (typeIndex >= count)
      return;
    callbacks[typeIndex] = fptr;
  }

  void reset() override {
    for (byte i = 0; i < count; i++) {
      values[i] = 0;
      valuesPrevious[i] = 0;
      rawValues[i] = 0;
      callbacks[i] = nullptr;
    }
    muxInput = 0;
    clockMux = 0;
    selectChannel(0);
  }

  int getValue(byte typeIndex) override {
    if (typeIndex >= count)
      return 0;
    return values[typeIndex];
  }
};

#endif