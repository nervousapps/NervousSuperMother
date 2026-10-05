#ifndef TriggerReader_h
#define TriggerReader_h

#include "HardwareControls.h"
#include "InputScanner.h"
#include "InputTypes.h"
#include <Bounce.h>

class TriggerReader : public InputScanner {
private:
  FallingTriggerCallback *fallingCallbacks;
  RisingTriggerCallback *risingCallbacks;
  byte count;
  Bounce *bounceTriggers;

public:
  TriggerReader() : count(TRIGGER_PINS), bounceTriggers(nullptr) {
    fallingCallbacks = new FallingTriggerCallback[TRIGGER_PINS];
    risingCallbacks = new RisingTriggerCallback[TRIGGER_PINS];
    for (byte i = 0; i < TRIGGER_PINS; i++) {
      fallingCallbacks[i] = nullptr;
      risingCallbacks[i] = nullptr;
    }
  }

  ~TriggerReader() {
    delete[] fallingCallbacks;
    delete[] risingCallbacks;
  }

  void init(Bounce *triggers) {
    this->bounceTriggers = triggers;
  }

  void read(byte typeIndex) override {
    if (typeIndex >= count || bounceTriggers == nullptr)
      return;
    bounceTriggers[typeIndex].update();
    if (bounceTriggers[typeIndex].fallingEdge()) {
      if (fallingCallbacks[typeIndex] != nullptr) {
        fallingCallbacks[typeIndex](typeIndex);
      }
    }
    if (bounceTriggers[typeIndex].risingEdge()) {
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