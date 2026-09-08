#ifndef MuxReader_h
#define MuxReader_h

#include "HardwareControls.h"
#include "InputScanner.h"
#include "InputTypes.h"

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

  void selectChannel(byte channel) {
    digitalWrite(MS0, channel & B0001);
    digitalWrite(MS1, channel & B0010);
    digitalWrite(MS2, channel & B0100);
    digitalWrite(MS3, channel & B1000);
  }

  void readChannel(byte typeIndex) {
    mux_read.update();
    if (mux_read.hasChanged()) {
      int muxRead = mux_read.getValue();
      if (muxRead > (rawValues[typeIndex] + HYSTERESIS) ||
          muxRead < (rawValues[typeIndex] - HYSTERESIS)) {
        rawValues[typeIndex] = muxRead;
        muxRead = (muxRead >> BIT_SHIFT);
        values[typeIndex] = muxRead;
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
  MuxReader() : muxInput(0), clockMux(0), count(MnumControls) {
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

  MuxReader(byte muxCount) : muxInput(0), clockMux(0), count(muxCount) {
    values = new unsigned int[muxCount];
    valuesPrevious = new unsigned int[muxCount];
    rawValues = new int[muxCount]();
    callbacks = new MuxControlChangeCallback[muxCount];
    for (byte i = 0; i < muxCount; i++) {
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

  void read(byte typeIndex) override {
    if (typeIndex >= count)
      return;
    // Select channel then read — callers using scan() benefit from 1ms
    // settling via pre-selection; direct read() relies on hysteresis + smoothing.
    selectChannel(typeIndex);
    readChannel(typeIndex);
  }

  void scan() {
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
