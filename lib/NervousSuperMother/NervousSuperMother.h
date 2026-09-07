#ifndef NervousSuperMother_h
#define NervousSuperMother_h

#include "hardware/HardwareControls.h"
#include "display/Display.h"
#include "display/DisplayDriver.h"
#include "hardware/SwitchReader.h"
#include "hardware/ButtonReader.h"
#include "hardware/EncoderReader.h"
#include "hardware/MuxReader.h"
#include "hardware/TriggerReader.h"
#include "hardware/CVReader.h"
#include "hardware/VolumeReader.h"

/*
 * NervousSuperMother(withDaddy)
 * v0.4.0 beta
 */
class NervousSuperMother
{

private:
  static NervousSuperMother *instance;
  NervousSuperMother();

  byte *inputs;

  byte ioNumber = 7;
  byte currentInput = 0;
  byte analogResolution = ANALOGRESOLUTION;

  // Switches
  bool *switches;
  bool *switchesPrevious;
  byte switchIndex;
  // Mux Controls
  unsigned int *muxcontrols;
  unsigned int *muxcontrolsPrevious;
  // Buttons
  bool *buttons;
  byte buttonIndex;
  bool *pushed;
  // Encoders
  long *encoders;
  long *encodersPrevious;
  byte encoderIndex;
  long *encodersMaxValue;
  // Triggers
  byte triggerIndex;
  // CVs
  unsigned int *cvs;
  unsigned int *cvsPrevious;
  byte cvIndex;

  // Reader instances
  SwitchReader  switchReaders[ANALOG_CONTROL_PINS];
  MuxReader     muxReaders[MnumControls];
  ButtonReader  buttonReaders[BUTTON_PINS];
  EncoderReader encoderReaders[NB_ENCODER];
  TriggerReader triggerReaders[TRIGGER_PINS];
  CVReader      cvReaders[CV_PINS];
  VolumeReader  volumeReader;
  DisplayDriver *displayDriver;
  
  // Display


  // Callbacks
  using PressCallback = void (*)(byte);
  PressCallback *inputsPressCallback;
  using LongPressCallback = void (*)(byte);
  LongPressCallback *inputsLongPressCallback;
  using DoublePressCallback = void (*)(byte);
  DoublePressCallback *inputsDoublePressCallback;
  elapsedMillis *inputsPressTime;
  using SwitchChangeCallback = void (*)(byte, bool);
  SwitchChangeCallback *inputsSwitchesChangeCallback;
  using MuxControlChangeCallback = void (*)(byte, unsigned int, int);
  MuxControlChangeCallback *inputsMuxControlsChangeCallback;
  using EncoderChangeCallback = void (*)(byte, long);
  EncoderChangeCallback *inputsEncoderChangeCallback;
  using FallingTriggerCallback = void (*)(byte);
  FallingTriggerCallback *inputsFallingTriggerCallback;
  using RisingTriggerCallback = void (*)(byte);
  RisingTriggerCallback *inputsRisingTriggerCallback;
  using CVChangeCallback = void (*)(byte, unsigned int, int);
  CVChangeCallback *inputsCVChangeCallback;
  using volChangeCallback = void (*)(float);
  volChangeCallback inputsvolChangeCallback;

  using CustomDisplayRefresh = void (*)();
  CustomDisplayRefresh customDisplayRefresh;
  String display_line_1;
  String display_line_2;
  String previous_display_line_1;
  String previous_display_line_2;

// Callbacks





  // Main clock
  elapsedMicros clockMain;
  const unsigned int intervalClockMain = 5000;
  // Display clock
  const unsigned int intervalDisplay = 1000;
  elapsedMicros clockDisplay;
  // Inputs clock
  const unsigned int intervalInputs = 100;
  elapsedMicros clockInputs;

public:
  static NervousSuperMother *getInstance();
  void init(byte *inputs);
  void update();
  int getInput(byte index);
  int getAnalogMaxValue();
  int getAnalogMinValue();
  void iterateInputs();
  void readCurrentInput();
  void updateEncodeursMaxValue(byte index, long encoderMax);
  void updateEncodeursValue(byte inputIndex, long encoderValue);
  void updateLine(byte line_nb, String line);
  void resetHandlers();
  void updateOneChar(byte line_nb, char one_char, int index);
  void refreshDisplay(bool force = false);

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
  void setHandleVolChange(volChangeCallback fptr);
  void setCustomDisplayRefresh(CustomDisplayRefresh fptr);
};

// Instance pre init
NervousSuperMother *NervousSuperMother::instance = nullptr;

/**
 * Constructor
 */
FLASHMEM NervousSuperMother::NervousSuperMother()
{
  this->inputs = new byte[this->ioNumber];
  for (byte i = 0; i < this->ioNumber; i++)
  {
    this->inputs[i] = 0;
  }

  // Switches
  this->switchIndex = 0;
  this->switches = new bool[ANALOG_CONTROL_PINS];
  this->switchesPrevious = new bool[ANALOG_CONTROL_PINS];
  this->inputsSwitchesChangeCallback = new SwitchChangeCallback[ANALOG_CONTROL_PINS];

  for (byte i = 0; i < ANALOG_CONTROL_PINS; i++)
  {
    this->switches[i] = 0;
    this->switchesPrevious[i] = 0;
    this->inputsSwitchesChangeCallback[i] = nullptr;
  }

  // Mux controls
  this->muxcontrols = new unsigned int[MnumControls];
  this->muxcontrolsPrevious = new unsigned int[MnumControls];
  this->inputsMuxControlsChangeCallback = new MuxControlChangeCallback[MnumControls];

  for (byte i = 0; i < MnumControls; i++)
  {
    this->muxcontrols[i] = 0;
    this->muxcontrolsPrevious[i] = 0;
    this->inputsMuxControlsChangeCallback[i] = nullptr;
  }

  // Buttons
  this->buttonIndex = 0;
  this->buttons = new bool[BUTTON_PINS];
  this->pushed = new bool[BUTTON_PINS];
  this->inputsPressCallback = new PressCallback[BUTTON_PINS];
  this->inputsLongPressCallback = new DoublePressCallback[BUTTON_PINS];
  this->inputsDoublePressCallback = new LongPressCallback[BUTTON_PINS];
  this->inputsPressTime = new elapsedMillis[BUTTON_PINS];

  for (byte i = 0; i < BUTTON_PINS; i++)
  {
    this->buttons[i] = true;
    this->pushed[i] = false;
    this->inputsPressCallback[i] = nullptr;
    this->inputsLongPressCallback[i] = nullptr;
    this->inputsDoublePressCallback[i] = nullptr;
    this->inputsPressTime[i] = 0;
  }

  // Encoders
  this->encoderIndex = 0;
  this->encoders = new long[NB_ENCODER];
  this->encodersPrevious = new long[NB_ENCODER];
  this->inputsEncoderChangeCallback = new EncoderChangeCallback[NB_ENCODER];
  this->encodersMaxValue = new long[NB_ENCODER];

  for (byte i = 0; i < NB_ENCODER; i++)
  {
    this->encoders[i] = 0;
    this->encodersPrevious[i] = -999;
    this->inputsEncoderChangeCallback[i] = nullptr;
    this->encodersMaxValue[i] = 0;
  }

  // Triggers
  this->triggerIndex = 0;
  this->inputsFallingTriggerCallback = new FallingTriggerCallback[TRIGGER_PINS];
  for (byte i = 0; i < TRIGGER_PINS; i++)
  {
    this->inputsFallingTriggerCallback[i] = nullptr;
  }
  this->inputsRisingTriggerCallback = new RisingTriggerCallback[TRIGGER_PINS];
  for (byte i = 0; i < TRIGGER_PINS; i++)
  {
    this->inputsRisingTriggerCallback[i] = nullptr;
  }

  // CVs
  this->cvIndex = 0;
  this->cvs = new unsigned int[CV_PINS];
  this->cvsPrevious = new unsigned int[CV_PINS];
  this->inputsCVChangeCallback = new CVChangeCallback[CV_PINS];

  for (byte i = 0; i < CV_PINS; i++)
  {
    this->cvs[i] = 0;
    this->cvsPrevious[i] = 0;
    this->inputsCVChangeCallback[i] = nullptr;
  }

  // Instantiate per-type readers (stack-allocated, default constructors)
  // switchReaders, muxReaders, buttonReaders, encoderReaders, triggerReaders, cvReaders initialized via default ctors
  // volumeReader initialized via default ctor

  // Display
  this->display_line_1 = "";
  this->display_line_2 = "";
  this->previous_display_line_1 = "";
  this->previous_display_line_2 = "";
  this->customDisplayRefresh = nullptr;
  this->displayDriver = new DisplayDriver(lcd);
  this->displayDriver = new DisplayDriver(lcd);
  }

/**
 * Singleton instance
 */
inline NervousSuperMother *NervousSuperMother::getInstance()
{
  if (!instance)
    instance = new NervousSuperMother;
  return instance;
}

/**
 * Init
 */
FLASHMEM inline void NervousSuperMother::init(byte *inputs)
{
  for (byte i = 0; i < this->ioNumber; i++)
  {
    this->inputs[i] = inputs[i];
  }
  setup_hardware_controls();
  setup_lcd();
}

/**
 * Reset
 */
inline void NervousSuperMother::resetHandlers()
{
  // Reset switch handlers
  // for(byte i = 0; i < ANALOG_CONTROL_PINS; i++){
  //   this->switches[i] = 0;
  //   this->switchesPrevious[i] = 0;
  //   this->inputsSwitchesChangeCallback[i] = nullptr;
  // }

  // Reset muxers handlers
  for (byte i = 0; i < MnumControls; i++)
  {
    this->muxcontrols[i] = 0;
    this->muxcontrolsPrevious[i] = 0;
    this->inputsMuxControlsChangeCallback[i] = nullptr;
  }

  // Reset buttons handlers
  for (byte i = 0; i < BUTTON_PINS; i++)
  {
    this->buttons[i] = true;
    this->pushed[i] = false;
    this->inputsPressCallback[i] = nullptr;
    this->inputsLongPressCallback[i] = nullptr;
    this->inputsDoublePressCallback[i] = nullptr;
    this->inputsPressTime[i] = 0;
  }

  // Reset encoders handlers
  for (byte i = 0; i < NB_ENCODER; i++)
  {
    this->encoders[i] = 0;
    this->encodersPrevious[i] = -999;
    this->inputsEncoderChangeCallback[i] = nullptr;
    this->encodersMaxValue[i] = 0;
  }

  // Reset reader handlers
  for (byte i = 0; i < ANALOG_CONTROL_PINS; i++)
    this->switchReaders[i].reset();
  for (byte i = 0; i < MnumControls; i++)
    this->muxReaders[i].reset();
  for (byte i = 0; i < BUTTON_PINS; i++)
    this->buttonReaders[i].reset();
  for (byte i = 0; i < NB_ENCODER; i++)
    this->encoderReaders[i].reset();
  for (byte i = 0; i < TRIGGER_PINS; i++)
    this->triggerReaders[i].reset();
  for (byte i = 0; i < CV_PINS; i++)
    this->cvReaders[i].reset();
  this->volumeReader.reset();
}

/**
 * Update
 */
inline void NervousSuperMother::update()
{
  // Main clock
  if (this->clockMain >= this->intervalClockMain)
  {
    this->clockMain = 0;
  }
  if (this->clockMain > this->intervalClockMain / 2)
  {
    if (this->clockDisplay >= this->intervalDisplay)
    {
      this->refreshDisplay();
      this->clockDisplay = 0;
    }
  }
  else
  {
    // AudioNoInterrupts();
    // Inputs
    // At the end of the clock we iterate to next input
    if (this->clockInputs >= this->intervalInputs)
    {
      this->iterateInputs();
      this->clockInputs = 0;
    }
    else
    {
      // Reading the current input
      this->readCurrentInput();
    }
    // AudioInterrupts();
  }
}

/**
 * Iterate over the inputs
 */
inline void NervousSuperMother::iterateInputs()
{
  this->currentInput++;
  this->currentInput = this->currentInput % this->ioNumber;
}

/**
 * Read value of current input
 */
inline void NervousSuperMother::readCurrentInput()
{
  switch (this->inputs[this->currentInput])
  {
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
inline int NervousSuperMother::getInput(byte index)
{
  switch (this->inputs[index])
  {
  default:
  case 0:
    // Empty
    return 0;
    break;

  case 1:
    // Switches
    return this->switchReaders[index].getValue(index);
    break;

  case 2:
    // Buttons
    return this->buttonReaders[index].getValue(index);
    break;

  case 3:
    // Encoder
    // Device is not saving encoders values, only the latest change
    return this->encoderReaders[index].getValue(index);
    break;

  case 4:
    // Triggers
    return 0;
    break;

  case 5:
    // CVs
    return this->cvReaders[index].getValue(index);
    break;

  case 6:
    // Volume
    return this->volumeReader.getValue(index);
    break;
  }
}

/**
 * Get min analog value according to resolution
 */
inline int NervousSuperMother::getAnalogMinValue()
{
  return 0;
}

/**
 * Get max analog value according to resolution
 */
inline int NervousSuperMother::getAnalogMaxValue()
{
  return (1 << this->analogResolution) - 1;
}

/**
 * Handle volume pot
 */
inline void NervousSuperMother::setHandleVolChange(volChangeCallback fptr)
{
  this->volumeReader.setHandler(fptr);
}

/**
 * Handle switches
 */
inline void NervousSuperMother::setHandleSwitchChange(byte inputIndex, SwitchChangeCallback fptr)
{
  this->switchReaders[inputIndex].setHandler(inputIndex, fptr);
}

/**
 * Handle Mux controls
 */
inline void NervousSuperMother::setHandleMuxControlChange(byte inputIndex, MuxControlChangeCallback fptr)
{
  this->muxReaders[inputIndex].setHandler(inputIndex, fptr);
}

/**
 * Get button value
 * @param byte inputeIndex The index of the input
 */

/**
 * Handle press down on a button
 */
inline void NervousSuperMother::setHandlePress(byte inputIndex, PressCallback fptr)
{
  this->inputsPressCallback[inputIndex] = fptr;
}

/**
 * Handle press up on a button
 */
inline void NervousSuperMother::setHandleDoublePress(byte inputIndex, DoublePressCallback fptr)
{
  this->inputsDoublePressCallback[inputIndex] = fptr;
}

/**
 * Handle long press down on a button
 */
inline void NervousSuperMother::setHandleLongPress(byte inputIndex, LongPressCallback fptr)
{
  this->inputsLongPressCallback[inputIndex] = fptr;
}

/**
 * Get encoder value
 * @param byte inputeIndex The index of the input
 */

/**
 * Handle encoder change
 */
inline void NervousSuperMother::setHandleEncoderChange(byte inputIndex, EncoderChangeCallback fptr)
{
  this->encoderReaders[inputIndex].setHandler(inputIndex, fptr);
}

/**
 * Update encoders max value
 * < 0 for reversed mode
 */
inline void NervousSuperMother::updateEncodeursMaxValue(byte inputIndex, long encoderMax)
{
  this->encodersMaxValue[inputIndex] = encoderMax * 4;
}

/**
 * Update encoders value
 */
inline void NervousSuperMother::updateEncodeursValue(byte inputIndex, long encoderValue)
{
  if (this->encodersMaxValue[inputIndex] < 0)
  {
    encoders_knob[inputIndex].write(-(encoderValue * 4));
  }
  else
  {
    encoders_knob[inputIndex].write(encoderValue * 4);
  }
}

/**
 * Get trigger
 * @param byte inputeIndex The index of the input
 */

/**
 * Handle falling trigger
 */
inline void NervousSuperMother::setHandleFallingTrigger(byte inputIndex, FallingTriggerCallback fptr)
{
  this->triggerReaders[inputIndex].setFallingHandler(inputIndex, fptr);
}

/**
 * Handle rising trigger
 */
inline void NervousSuperMother::setHandleRisingTrigger(byte inputIndex, RisingTriggerCallback fptr)
{
  this->triggerReaders[inputIndex].setRisingHandler(inputIndex, fptr);
}

/**
 * Get CVx value
 * @param byte inputeIndex The index of the input
 */

/**
 * Handle CVs
 */
inline void NervousSuperMother::setHandleCVChange(byte inputIndex, CVChangeCallback fptr)
{
  this->cvReaders[inputIndex].setHandler(inputIndex, fptr);
}

/**
 * Handle custom display refresh
 */
inline void NervousSuperMother::setCustomDisplayRefresh(CustomDisplayRefresh fptr)
{
  this->displayDriver->setCustomDisplayRefresh(fptr);
}

/**
 * Update entire line to display
 */
inline void NervousSuperMother::updateLine(byte line_nb, String line)
{
  if (line_nb == 1)
    {
      this->display_line_1 = line;
      if (this->display_line_1.length() < 20)
      {
        for (byte i = this->display_line_1.length(); i < 20; i++)
        {
          this->display_line_1 = this->display_line_1 + " ";
        }
      }
      lcd.setCursor(0, 0);
      lcd.print(this->display_line_1);
    }
    else if (line_nb == 2)
    {
      this->display_line_2 = line;
      if (this->display_line_2.length() < 20)
      {
        for (byte i = this->display_line_2.length(); i < 20; i++)
        {
          this->display_line_2 = this->display_line_2 + " ";
        }
      }
      lcd.setCursor(0, 1);
      lcd.print(this->display_line_2);
    }
    else if (line_nb == -1)
    {
      lcd.setCursor(0, 0);
      lcd.print(this->display_line_1);
      lcd.setCursor(0, 1);
      lcd.print(this->display_line_2);
    }}

/**
 * Update one char in line to display
 */
inline void NervousSuperMother::updateOneChar(byte line_nb, char one_char, int index)
{
  if (index < 20 && index >= 0)
    {
      if (line_nb == 1)
      {
        this->display_line_1[index] = one_char;
        lcd.setCursor(0, 0);
        lcd.print(this->display_line_1);
      }
      else if (line_nb == 2)
      {
        this->display_line_2[index] = one_char;
        lcd.setCursor(0, 1);
        lcd.print(this->display_line_2);
      }
    }}

/**
 * Refresh the display
 */
inline void NervousSuperMother::refreshDisplay(bool force)
{
  if (force)
    {
      lcd.setCursor(0, 0);
      lcd.print(this->display_line_1);
      lcd.setCursor(0, 1);
      lcd.print(this->display_line_2);
    }
    else
    {
      if (this->display_line_1 != this->previous_display_line_1)
      {
        lcd.setCursor(0, 0);
        lcd.print(this->display_line_1);
        this->previous_display_line_1 = this->display_line_1;
      }
      if (this->display_line_2 != this->previous_display_line_2)
      {
        lcd.setCursor(0, 1);
        lcd.print(this->display_line_2);
        this->previous_display_line_2 = this->display_line_2;
      }
    }
    if (this->customDisplayRefresh != nullptr)
    {
      this->customDisplayRefresh();
    }}

#endif
