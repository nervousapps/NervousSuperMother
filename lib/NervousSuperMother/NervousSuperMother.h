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

  // Switches
  byte switchIndex;
  // Mux Controls
  // Buttons
  byte buttonIndex;
  // Encoders
  byte encoderIndex;
  // Triggers
  byte triggerIndex;
  // CVs
  byte cvIndex;

  // Reader instances
  SwitchReader switchReaders[ANALOG_CONTROL_PINS];
  MuxReader muxReader;
  ButtonReader buttonReaders[BUTTON_PINS];
  EncoderReader encoderReaders[NB_ENCODER];
  TriggerReader triggerReaders[TRIGGER_PINS];
  CVReader cvReaders[CV_PINS];
  VolumeReader volumeReader;
  DisplayDriver *displayDriver;

  // Display

  // Main clock
  elapsedMicros clockMain;
  const unsigned int intervalClockMain = 5000;
  // Display clock
  const unsigned int intervalDisplay = 33000;
  elapsedMicros clockDisplay;
  // Inputs clock
  const unsigned int intervalInputs = 5000;
  elapsedMicros clockInputs;

public:
  static NervousSuperMother *getInstance();
  void init(byte *inputs);
  void update();
  int getInput(byte index);
  void iterateInputs();
  void readCurrentInput();
  void updateEncodeursMaxValue(byte index, long encoderMax);
  void updateEncodeursValue(byte inputIndex, long encoderValue);
  void updateLine(byte line_nb, String line);
  void resetHandlers();
  void updateOneChar(byte line_nb, char one_char, int index);
  void refreshDisplay(bool force = false);
  void drawBarGraph(byte line, byte startCol, byte width, byte percent);
  void drawDoubleHeight(byte line, const char *text, bool useFlash = false);
  void drawIcon(byte col, byte row, byte iconType);
  void allocateBarChars();
  void allocateIconChars();
  void defineCustomChar(byte slot, const byte bitmap[8]);
  void writeChar(byte lcdRow, byte lcdCol, char c);

  // Callbacks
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

/**
 * Singleton instance
 */
inline NervousSuperMother *NervousSuperMother::getInstance() {
  if (!instance)
    instance = new NervousSuperMother;
  return instance;
}

/**
 * Init
 */
FLASHMEM inline void NervousSuperMother::init(byte *inputs) {
  for (byte i = 0; i < this->ioNumber; i++) {
    this->inputs[i] = inputs[i];
  }
  setup_hardware_controls();
  this->displayDriver->setupLCD();
}

/**
 * Reset
 */
inline void NervousSuperMother::resetHandlers() {
  // Reset reader handlers
  this->muxReader.reset();
  for (byte i = 0; i < BUTTON_PINS; i++)
    this->buttonReaders[i].reset();
  for (byte i = 0; i < NB_ENCODER; i++)
    this->encoderReaders[i].reset();
  for (byte i = 0; i < TRIGGER_PINS; i++)
    this->triggerReaders[i].reset();
  for (byte i = 0; i < CV_PINS; i++)
    this->cvReaders[i].reset();
}

/**
 * Update
 */
inline void NervousSuperMother::update() {
  // Scan mux channels (cycled internally with 1ms settling)
  this->muxReader.scan();

  // Main clock
  if (this->clockMain >= this->intervalClockMain) {
    this->clockMain = 0;
  }
  if (this->clockMain > this->intervalClockMain / 2) {
    if (this->clockDisplay >= this->intervalDisplay) {
      this->refreshDisplay();
      this->clockDisplay = 0;
    }
  } else {
    // AudioNoInterrupts();
    // Inputs
    // At the end of the clock we iterate to next input
    if (this->clockInputs >= this->intervalInputs) {
      this->iterateInputs();
      this->clockInputs = 0;
    } else {
      // Reading the current input
      this->readCurrentInput();
    }
    // AudioInterrupts();
  }
}

/**
 * Iterate over the inputs
 */
inline void NervousSuperMother::iterateInputs() {
  this->currentInput++;
  this->currentInput = this->currentInput % this->ioNumber;
}

/**
 * Read value of current input
 */
inline void NervousSuperMother::readCurrentInput() {
  switch (this->inputs[this->currentInput]) {
  default:
  case 0:
    // Silence is golden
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

/**
 * Get switch value
 * @param byte inputeIndex The index of the input
 */

/**
 * Get muxer controls value
 */

/**
 * Get input value
 * @param byte index The index of the input
 */
inline int NervousSuperMother::getInput(byte index) {
  if (index >= this->ioNumber) {
    Serial.println("getInput: index out of range");
    return 0;
  }
  switch (this->inputs[index]) {
  default:
  case 0:
    // Empty
    return 0;
    break;

  case 1:
    // Switches
    if (index >= ANALOG_CONTROL_PINS)
      return 0;
    return this->switchReaders[index].getValue(index);
    break;

  case 2:
    // Buttons
    if (index >= BUTTON_PINS)
      return 0;
    return this->buttonReaders[index].getValue(index);
    break;

  case 3:
    // Encoder
    // Device is not saving encoders values, only the latest change
    if (index >= NB_ENCODER)
      return 0;
    return this->encoderReaders[index].getValue(index);
    break;

  case 4:
    // Triggers
    return 0;
    break;

  case 5:
    // CVs
    if (index >= CV_PINS)
      return 0;
    return this->cvReaders[index].getValue(index);
    break;

  case 6:
    // Volume
    return this->volumeReader.getValue(index);
    break;
  }
}

/**
 * Handle volume pot
 */
inline void NervousSuperMother::setHandleVolChange(VolChangeCallback fptr) {
  this->volumeReader.setHandler(fptr);
}

/**
 * Handle switches
 */
inline void NervousSuperMother::setHandleSwitchChange(byte inputIndex, SwitchChangeCallback fptr) {
  if (inputIndex >= ANALOG_CONTROL_PINS) {
    Serial.println("setHandleSwitchChange: inputIndex out of range");
    return;
  }
  this->switchReaders[inputIndex].setHandler(inputIndex, fptr);
}

/**
 * Handle Mux controls
 */
inline void NervousSuperMother::setHandleMuxControlChange(byte inputIndex,
                                                          MuxControlChangeCallback fptr) {
  if (inputIndex >= MnumControls) {
    Serial.println("setHandleMuxControlChange: inputIndex out of range");
    return;
  }
  this->muxReader.setHandler(inputIndex, fptr);
}

/**
 * Get button value
 * @param byte inputeIndex The index of the input
 */

/**
 * Handle press down on a button
 */
inline void NervousSuperMother::setHandlePress(byte inputIndex, PressCallback fptr) {
  if (inputIndex >= BUTTON_PINS) {
    Serial.println("setHandlePress: inputIndex out of range");
    return;
  }
  this->buttonReaders[inputIndex].setPressHandler(inputIndex, fptr);
}

/**
 * Handle press up on a button
 */
inline void NervousSuperMother::setHandleDoublePress(byte inputIndex, DoublePressCallback fptr) {
  if (inputIndex >= BUTTON_PINS) {
    Serial.println("setHandleDoublePress: inputIndex out of range");
    return;
  }
  this->buttonReaders[inputIndex].setDoublePressHandler(inputIndex, fptr);
}

/**
 * Handle long press down on a button
 */
inline void NervousSuperMother::setHandleLongPress(byte inputIndex, LongPressCallback fptr) {
  if (inputIndex >= BUTTON_PINS) {
    Serial.println("setHandleLongPress: inputIndex out of range");
    return;
  }
  this->buttonReaders[inputIndex].setLongPressHandler(inputIndex, fptr);
}

/**
 * Get encoder value
 * @param byte inputeIndex The index of the input
 */

/**
 * Handle encoder change
 */
inline void NervousSuperMother::setHandleEncoderChange(byte inputIndex,
                                                       EncoderChangeCallback fptr) {
  if (inputIndex >= NB_ENCODER) {
    Serial.println("setHandleEncoderChange: inputIndex out of range");
    return;
  }
  this->encoderReaders[inputIndex].setHandler(inputIndex, fptr);
}

/**
 * Update encoders max value
 * < 0 for reversed mode
 */
inline void NervousSuperMother::updateEncodeursMaxValue(byte inputIndex, long encoderMax) {
  if (inputIndex >= NB_ENCODER) {
    Serial.println("updateEncodeursMaxValue: inputIndex out of range");
    return;
  }
  this->encoderReaders[inputIndex].setMaxValue(inputIndex, encoderMax);
}

/**
 * Update encoders value
 */
inline void NervousSuperMother::updateEncodeursValue(byte inputIndex, long encoderValue) {
  if (inputIndex >= NB_ENCODER) {
    Serial.println("updateEncodeursValue: inputIndex out of range");
    return;
  }
  this->encoderReaders[inputIndex].setValue(inputIndex, encoderValue);
}

/**
 * Get trigger
 * @param byte inputeIndex The index of the input
 */

/**
 * Handle falling trigger
 */
inline void NervousSuperMother::setHandleFallingTrigger(byte inputIndex,
                                                        FallingTriggerCallback fptr) {
  if (inputIndex >= TRIGGER_PINS) {
    Serial.println("setHandleFallingTrigger: inputIndex out of range");
    return;
  }
  this->triggerReaders[inputIndex].setFallingHandler(inputIndex, fptr);
}

/**
 * Handle rising trigger
 */
inline void NervousSuperMother::setHandleRisingTrigger(byte inputIndex,
                                                       RisingTriggerCallback fptr) {
  if (inputIndex >= TRIGGER_PINS) {
    Serial.println("setHandleRisingTrigger: inputIndex out of range");
    return;
  }
  this->triggerReaders[inputIndex].setRisingHandler(inputIndex, fptr);
}

/**
 * Get CVx value
 * @param byte inputeIndex The index of the input
 */

/**
 * Handle CVs
 */
inline void NervousSuperMother::setHandleCVChange(byte inputIndex, CVChangeCallback fptr) {
  if (inputIndex >= CV_PINS) {
    Serial.println("setHandleCVChange: inputIndex out of range");
    return;
  }
  this->cvReaders[inputIndex].setHandler(inputIndex, fptr);
}

/**
 * Handle custom display refresh
 */
inline void NervousSuperMother::setCustomDisplayRefresh(void (*fptr)()) {
  this->displayDriver->setCustomDisplayRefresh(fptr);
}

/**
 * Update entire line to display
 */
inline void NervousSuperMother::updateLine(byte line_nb, String line) {
  this->displayDriver->updateLine(line_nb, line.c_str());
}

/**
 * Update one char in line to display
 */
inline void NervousSuperMother::updateOneChar(byte line_nb, char one_char, int index) {
  this->displayDriver->updateOneChar(line_nb, one_char, index);
}

/**
 * Refresh the display
 */
inline void NervousSuperMother::refreshDisplay(bool force) {
  this->displayDriver->refreshDisplay(force);
}

/**
 * Draw a bar graph on the display
 */
inline void NervousSuperMother::drawBarGraph(byte line, byte startCol, byte width, byte percent) {
  this->displayDriver->drawBarGraph(line, startCol, width, percent);
}

/**
 * Draw double-height text
 */
inline void NervousSuperMother::drawDoubleHeight(byte line, const char *text, bool useFlash) {
  this->displayDriver->drawDoubleHeight(line, text, useFlash);
}

/**
 * Draw a status icon
 */
inline void NervousSuperMother::drawIcon(byte col, byte row, byte iconType) {
  this->displayDriver->drawIcon(col, row, iconType);
}

/**
 * Allocate bar graph custom characters (slots 0-4)
 */
inline void NervousSuperMother::allocateBarChars() {
  this->displayDriver->allocateBarChars();
}

/**
 * Allocate status icon custom characters (slots 5-7)
 */
inline void NervousSuperMother::allocateIconChars() {
  this->displayDriver->allocateIconChars();
}

/**
 * Define a custom character in CGRAM via the DisplayDriver batch mechanism.
 */
inline void NervousSuperMother::defineCustomChar(byte slot, const byte bitmap[8]) {
  this->displayDriver->defineCustomChar(slot, bitmap);
}

/**
 * Write a single character directly to the LCD at (row, col).
 */
inline void NervousSuperMother::writeChar(byte lcdRow, byte lcdCol, char c) {
  this->displayDriver->writeChar(lcdRow, lcdCol, c);
}

#endif
