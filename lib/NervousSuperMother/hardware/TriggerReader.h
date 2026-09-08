#ifndef TriggerReader_h
#define TriggerReader_h

#include "HardwareControls.h"
#include "InputScanner.h"
#include "InputTypes.h"

class TriggerReader : public InputScanner {
private:
  FallingTriggerCallback *fallingCallbacks;
  RisingTriggerCallback *risingCallbacks;
  byte count;

public:
  TriggerReader() : count(1) {
    fallingCallbacks = new FallingTriggerCallback[1];
    risingCallbacks = new RisingTriggerCallback[1];
    for (byte i = 0; i < 1; i++) {
      fallingCallbacks[i] = nullptr;
      risingCallbacks[i] = nullptr;
    }
  }

  TriggerReader(byte triggerCount) : count(triggerCount) {
    fallingCallbacks = new FallingTriggerCallback[triggerCount];
    risingCallbacks = new RisingTriggerCallback[triggerCount];
    for (byte i = 0; i < triggerCount; i++) {
      fallingCallbacks[i] = nullptr;
      risingCallbacks[i] = nullptr;
    }
  }

  ~TriggerReader() {
    delete[] fallingCallbacks;
    delete[] risingCallbacks;
  }

  void read(byte typeIndex) override {
    digital_trigger[typeIndex].update();
    if (digital_trigger[typeIndex].fallingEdge()) {
      if (fallingCallbacks[0] != nullptr) {
        fallingCallbacks[0](typeIndex);
      }
    }
    if (digital_trigger[typeIndex].risingEdge()) {
      if (risingCallbacks[0] != nullptr) {
        risingCallbacks[0](typeIndex);
      }
    }
  }

  void setFallingHandler(byte typeIndex, FallingTriggerCallback fptr) {
    (void)typeIndex;
    fallingCallbacks[0] = fptr;
  }

  void setRisingHandler(byte typeIndex, RisingTriggerCallback fptr) {
    (void)typeIndex;
    risingCallbacks[0] = fptr;
  }

  void reset() override {
    fallingCallbacks[0] = nullptr;
    risingCallbacks[0] = nullptr;
  }
};

#endif
