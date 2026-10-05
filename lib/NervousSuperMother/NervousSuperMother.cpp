#include "NervousSuperMother.h"

NervousSuperMother *NervousSuperMother::instance = nullptr;

FLASHMEM NervousSuperMother::NervousSuperMother() {
  this->inputs = new byte[this->ioNumber];
  for (byte i = 0; i < this->ioNumber; i++) {
    this->inputs[i] = 0;
  }
  this->switchIndex = 0;
  this->buttonIndex = 0;
  this->encoderIndex = 0;
  this->triggerIndex = 0;
  this->cvIndex = 0;

  // Point to global hardware arrays (defined in HardwareControls.cpp)
  extern ResponsiveAnalogRead analog_controls[];
  extern ResponsiveAnalogRead mux_read;
  extern ResponsiveAnalogRead volPot;
  extern ResponsiveAnalogRead cv_controls[];
  extern Bounce digital_button[];
  extern Bounce digital_trigger[];
  extern Encoder encoders_knob[];

  this->analogControls = analog_controls;
  this->muxRead = &mux_read;
  this->volPot = &volPot;
  this->cvControls = cv_controls;
  this->digitalButton = digital_button;
  this->digitalTrigger = digital_trigger;
  this->encodersKnob = encoders_knob;

  // Inject hardware arrays into readers
  for (int i = 0; i < ANALOG_CONTROL_PINS; i++) {
    this->switchReaders[i].init(this->analogControls);
  }
  this->muxReader.init(this->muxRead);
  this->volumeReader.init(this->volPot);
  for (int i = 0; i < CV_PINS; i++) {
    this->cvReaders[i].init(this->cvControls);
  }
  for (int i = 0; i < BUTTON_PINS; i++) {
    this->buttonReaders[i].init(this->digitalButton);
  }
  for (int i = 0; i < TRIGGER_PINS; i++) {
    this->triggerReaders[i].init(this->digitalTrigger);
  }
  for (int i = 0; i < NB_ENCODER; i++) {
    this->encoderReaders[i].init(this->encodersKnob);
  }

  this->displayDriver = new DisplayDriver(lcd);
}
