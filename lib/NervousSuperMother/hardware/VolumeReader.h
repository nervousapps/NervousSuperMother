#ifndef VolumeReader_h
#define VolumeReader_h

#include "HardwareControls.h"
#include "InputScanner.h"
#include "InputTypes.h"
#include <ResponsiveAnalogRead.h>

class VolumeReader : public InputScanner {
private:
  VolChangeCallback callback;
  ResponsiveAnalogRead *volPot;

public:
  VolumeReader() : callback(nullptr), volPot(nullptr) {}

  void init(ResponsiveAnalogRead *volPot) {
    this->volPot = volPot;
  }

  void read(byte typeIndex) override {
    (void)typeIndex;
    if (volPot == nullptr)
      return;
    volPot->update();
    if (volPot->hasChanged() && callback != nullptr) {
      callback(volPot->getValue());
    }
  }

  void setHandler(VolChangeCallback fptr) {
    callback = fptr;
  }

  void reset() override {
    callback = nullptr;
  }

  int getValue(byte typeIndex) override {
    if (volPot == nullptr)
      return 0;
    return volPot->getValue();
  }
};

#endif