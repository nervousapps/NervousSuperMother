#ifndef NervousSuperMother_h
#define NervousSuperMother_h

// clang-format off
#include "hardware/pins.h"
#include "display/Display.h"
#include "display/DisplayDriver.h"
#include "hardware/ButtonReader.h"
#include "hardware/CVReader.h"
#include "hardware/EncoderReader.h"
#include "hardware/HardwareControls.h"
#include "hardware/MuxReader.h"
#include "hardware/SwitchReader.h"
#include "hardware/TriggerReader.h"
#include "hardware/VolumeReader.h"
// clang-format on

/*
 * NervousSuperMother(withDaddy)
 * v0.4.0 beta
 */
class NervousSuperMother {
private:
  static NervousSuperMother *instance;
  NervousSuperMother();

  byte *inputs;

  byte ioNumber = 7;
  byte currentInput = 0;

  byte switchIndex;
  byte buttonIndex;
  byte encoderIndex;
  byte triggerIndex;
  byte cvIndex;

  // Hardware control arrays (pointers to globals defined in HardwareControls.cpp)
  ResponsiveAnalogRead* analogControls;
  ResponsiveAnalogRead* muxRead;
  ResponsiveAnalogRead* volPot;
  ResponsiveAnalogRead* cvControls;
  Bounce* digitalButton;
  Bounce* digitalTrigger;
  Encoder* encodersKnob;

  SwitchReader switchReaders[ANALOG_CONTROL_PINS];
  MuxReader muxReader;
  ButtonReader buttonReaders[BUTTON_PINS];
  EncoderReader encoderReaders[NB_ENCODER];
  TriggerReader triggerReaders[TRIGGER_PINS];
  CVReader cvReaders[CV_PINS];
  VolumeReader volumeReader;
  DisplayDriver *displayDriver;

  elapsedMicros clockMain;
  const unsigned int intervalClockMain = 5000;
  const unsigned int intervalDisplay = 33000;
  elapsedMicros clockDisplay;
  const unsigned int intervalInputs = 5000;
  elapsedMicros clockInputs;

public:
  static NervousSuperMother *getInstance();
  void init(byte *inputs);
  void update();
  void iterateInputs();
  void readCurrentInput();
  void updateEncodeursMaxValue(byte index, long encoderMax);
  void updateEncodeursValue(byte inputIndex, long encoderValue);
  void updateLine(byte line_nb, String line);
  void refreshDisplay(bool force = false);
  void drawProgressbar(byte percent, byte barWidth = 20);
  void drawPanBar(byte percent, byte barWidth = 20);
  void allocateBarChars();
  void defineCustomChar(byte slot, const byte bitmap[8]);
  void beginCustomCharBatch();
  void endCustomCharBatch();
  void writeChar(byte lcdRow, byte lcdCol, char c);
  void updateOneChar(byte line_nb, char one_char, int index);

  void setHandlePress(byte inputIndex, PressCallback fptr);
  void setHandleLongPress(byte inputIndex, LongPressCallback fptr);
  void setHandleDoublePress(byte inputIndex, DoublePressCallback fptr);
  void setHandleSwitchChange(byte inputIndex, SwitchChangeCallback fptr);
  void setHandleMuxControlChange(byte inputIndex, MuxControlChangeCallback fptr);
  void setHandleEncoderChange(byte inputIndex, EncoderChangeCallback fptr);
  void setHandleFallingTrigger(byte inputIndex, FallingTriggerCallback fptr);
  void setHandleRisingTrigger(byte inputIndex, RisingTriggerCallback fptr);
  void setHandleCVChange(byte inputIndex, CVChangeCallback fptr);
  void setHandleVolChange(VolChangeCallback fptr);
  void setCustomDisplayRefresh(void (*fptr)());
};

// Instance pre init — defined in NervousSuperMother.cpp

inline NervousSuperMother *NervousSuperMother::getInstance() {
  if (!instance)
    instance = new NervousSuperMother;
  return instance;
}

FLASHMEM inline void NervousSuperMother::init(byte *inputs) {
  for (byte i = 0; i < this->ioNumber; i++) {
    this->inputs[i] = inputs[i];
  }
  setup_hardware_controls();
  this->displayDriver->setupLCD();
}

inline void NervousSuperMother::update() {
  // Scan mux channels (cycled internally with 1ms settling)
  this->muxReader.scan();

  if (this->clockMain >= this->intervalClockMain) {
    this->clockMain = 0;
  }
  if (this->clockMain > this->intervalClockMain / 2) {
    if (this->clockDisplay >= this->intervalDisplay) {
      this->refreshDisplay();
      this->clockDisplay = 0;
    }
  } else {
    // At the end of the clock we iterate to next input
    if (this->clockInputs >= this->intervalInputs) {
      this->iterateInputs();
      this->clockInputs = 0;
    } else {
      this->readCurrentInput();
    }
  }
}

inline void NervousSuperMother::iterateInputs() {
  this->currentInput++;
  this->currentInput = this->currentInput % this->ioNumber;
}

inline void NervousSuperMother::readCurrentInput() {
  switch (this->inputs[this->currentInput]) {
  default:
  case 0:
    break;

  case 1:
    if (this->switchIndex < ANALOG_CONTROL_PINS)
      this->switchReaders[this->switchIndex].read(this->switchIndex);
    this->switchIndex++;
    if (this->switchIndex >= ANALOG_CONTROL_PINS)
      this->switchIndex = 0;
    break;

  case 2:
    if (this->buttonIndex < BUTTON_PINS)
      this->buttonReaders[this->buttonIndex].read(this->buttonIndex);
    this->buttonIndex++;
    if (this->buttonIndex >= BUTTON_PINS)
      this->buttonIndex = 0;
    break;

  case 3:
    // Device is not saving encoders values, only the latest change
    if (this->encoderIndex < NB_ENCODER)
      this->encoderReaders[this->encoderIndex].read(this->encoderIndex);
    this->encoderIndex++;
    if (this->encoderIndex >= NB_ENCODER)
      this->encoderIndex = 0;
    break;

  case 4:
    if (this->triggerIndex < TRIGGER_PINS)
      this->triggerReaders[this->triggerIndex].read(this->triggerIndex);
    this->triggerIndex++;
    if (this->triggerIndex >= TRIGGER_PINS)
      this->triggerIndex = 0;
    break;

  case 5:
    if (this->cvIndex < CV_PINS)
      this->cvReaders[this->cvIndex].read(this->cvIndex);
    this->cvIndex++;
    if (this->cvIndex >= CV_PINS)
      this->cvIndex = 0;
    break;

  case 6:
    this->volumeReader.read(0);
    break;
  }
}

inline void NervousSuperMother::setHandleVolChange(VolChangeCallback fptr) {
  this->volumeReader.setHandler(fptr);
}

inline void NervousSuperMother::setHandleSwitchChange(byte inputIndex, SwitchChangeCallback fptr) {
  this->switchReaders[inputIndex].setHandler(inputIndex, fptr);
}

inline void NervousSuperMother::setHandleMuxControlChange(byte inputIndex,
                                                          MuxControlChangeCallback fptr) {
  this->muxReader.setHandler(inputIndex, fptr);
}

inline void NervousSuperMother::setHandlePress(byte inputIndex, PressCallback fptr) {
  this->buttonReaders[inputIndex].setPressHandler(inputIndex, fptr);
}

inline void NervousSuperMother::setHandleDoublePress(byte inputIndex, DoublePressCallback fptr) {
  this->buttonReaders[inputIndex].setDoublePressHandler(inputIndex, fptr);
}

inline void NervousSuperMother::setHandleLongPress(byte inputIndex, LongPressCallback fptr) {
  this->buttonReaders[inputIndex].setLongPressHandler(inputIndex, fptr);
}

inline void NervousSuperMother::setHandleEncoderChange(byte inputIndex,
                                                       EncoderChangeCallback fptr) {
  this->encoderReaders[inputIndex].setHandler(inputIndex, fptr);
}

// < 0 for reversed mode
inline void NervousSuperMother::updateEncodeursMaxValue(byte inputIndex, long encoderMax) {
  this->encoderReaders[inputIndex].setMaxValue(inputIndex, encoderMax);
}

inline void NervousSuperMother::updateEncodeursValue(byte inputIndex, long encoderValue) {
  this->encoderReaders[inputIndex].setValue(inputIndex, encoderValue);
}

inline void NervousSuperMother::setHandleFallingTrigger(byte inputIndex,
                                                        FallingTriggerCallback fptr) {
  this->triggerReaders[inputIndex].setFallingHandler(inputIndex, fptr);
}

inline void NervousSuperMother::setHandleRisingTrigger(byte inputIndex,
                                                       RisingTriggerCallback fptr) {
  this->triggerReaders[inputIndex].setRisingHandler(inputIndex, fptr);
}

inline void NervousSuperMother::setHandleCVChange(byte inputIndex, CVChangeCallback fptr) {
  this->cvReaders[inputIndex].setHandler(inputIndex, fptr);
}

inline void NervousSuperMother::setCustomDisplayRefresh(void (*fptr)()) {
  this->displayDriver->setCustomDisplayRefresh(fptr);
}

inline void NervousSuperMother::updateLine(byte line_nb, String line) {
  this->displayDriver->updateLine(line_nb, line.c_str());
}

inline void NervousSuperMother::refreshDisplay(bool force) {
  this->displayDriver->refreshDisplay(force);
}

inline void NervousSuperMother::drawProgressbar(byte percent, byte barWidth) {
  this->displayDriver->drawProgressbar(percent, barWidth);
}

inline void NervousSuperMother::drawPanBar(byte percent, byte barWidth) {
  this->displayDriver->drawPanBar(percent, barWidth);
}

inline void NervousSuperMother::allocateBarChars() {
  this->displayDriver->allocateBarChars();
}

inline void NervousSuperMother::defineCustomChar(byte slot, const byte bitmap[8]) {
  this->displayDriver->defineCustomChar(slot, bitmap);
}

inline void NervousSuperMother::beginCustomCharBatch() {
  this->displayDriver->beginCustomCharBatch();
}

inline void NervousSuperMother::endCustomCharBatch() {
  this->displayDriver->endCustomCharBatch();
}

inline void NervousSuperMother::writeChar(byte lcdRow, byte lcdCol, char c) {
  this->displayDriver->writeChar(lcdRow, lcdCol, c);
}

inline void NervousSuperMother::updateOneChar(byte line_nb, char one_char, int index) {
  this->displayDriver->updateOneChar(line_nb, one_char, index);
}

#endif
