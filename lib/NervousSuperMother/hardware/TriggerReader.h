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
  TriggerReader() : count(TRIGGER_PINS) {
    fallingCallbacks = new FallingTriggerCallback[TRIGGER_PINS];
    risingCallbacks = new RisingTriggerCallback[TRIGGER_PINS];
    for (byte i = 0; i < TRIGGER_PINS; i++) {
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
    if (typeIndex >= count)
      return;
    digital_trigger[typeIndex].update();
    if (digital_trigger[typeIndex].fallingEdge()) {
      if (fallingCallbacks[typeIndex] != nullptr) {
        fallingCallbacks[typeIndex](typeIndex);
      }
    }
    if (digital_trigger[typeIndex].risingEdge()) {
      if (risingCallbacks[typeIndex] != nullptr) {
        risingCallbacks[typeIndex](typeIndex);
      }
    }
  }

  void setFallingHandler(byte typeIndex, FallingTriggerCallback fptr) {
    if (typeIndex >= count)
      return;
    fallingCallbacks[typeIndex] = fptr;
  }

  void setRisingHandler(byte typeIndex, RisingTriggerCallback fptr) {
    if (typeIndex >= count)
      return;
    risingCallbacks[typeIndex] = fptr;
  }

  void reset() override {
    for (byte i = 0; i < count; i++) {
      fallingCallbacks[i] = nullptr;
      risingCallbacks[i] = nullptr;
    }
  }
};

#endif
