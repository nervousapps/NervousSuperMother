#ifndef VolumeReader_h
#define VolumeReader_h

#include "HardwareControls.h"
#include "InputScanner.h"
#include "InputTypes.h"

class VolumeReader : public InputScanner {
private:
  VolChangeCallback callback;

public:
  VolumeReader() : callback(nullptr) {}

  void read(byte typeIndex) override {
    (void)typeIndex;
    volPot.update();
    if (volPot.hasChanged() && callback != nullptr) {
      callback(volPot.getValue());
    }
  }

  void setHandler(VolChangeCallback fptr) {
    callback = fptr;
  }

  void reset() override {
    callback = nullptr;
  }

  int getValue(byte typeIndex) override {
    return volPot.getValue();
  }
};

#endif
