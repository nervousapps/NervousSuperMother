#ifndef HardwareControls_h
#define HardwareControls_h

#include "Arduino.h"
// include the ResponsiveAnalogRead library for analog smoothing
#include <ResponsiveAnalogRead.h>
// include the Bounce library for 'de-bouncing' switches -- removing electrical chatter as contacts settle
#include <Bounce.h>
// This optional setting causes Encoder to use more optimized code,
// It must be defined before Encoder.h is included.
#define ENCODER_OPTIMIZE_INTERRUPTS
#include <Encoder.h>
#include "pins.h"

const byte ANALOGRESOLUTION = 10;

// ******ANALOG CONSTANT VALUES********
const int ANALOG_CONTROL_PINS = 3;
const int ANALOG_CONTROL[ANALOG_CONTROL_PINS] = {
    SW1,
    SW2,
    SW3};

const int MUX_CONTROL[MnumControls] = {
    SLIDE1,
    SLIDE2,
    SLIDE3,
    SLIDE4,
    SLIDE5,
    SLIDE6,
    SLIDE7,
    SLIDE8,
    SLIDE9,
    SLIDE10,
    POT1,
    POT2,
    POT3,
    POT4,
    POT5};

// ******BUTTONS CONSTANT VALUES********
const int BUTTON_PINS = 2; // number of Digital trigger PINS
const int BOUNCE_TIME = 5; // 5 ms is usually sufficient

// define the pins and notes for digital events
const int BUTTONS[BUTTON_PINS] = {
    ENC1_SW,
    ENC2_SW};

// ******TRIGGERS CONSTANT VALUES********
const int TRIGGER_PINS = 2;
const int TRIGGERS[TRIGGER_PINS] = {
    TRIG1,
    TRIG2,
};

// ******CVs CONSTANT VALUES********
const int CV_PINS = 4;
const int CVs[CV_PINS] = {
    CV1,
    CV2,
    CV3,
    CV4};

//******VARIABLES***********

//************INITIALIZE LIBRARY OBJECTS**************

// initialize the ReponsiveAnalogRead objects for switches
extern ResponsiveAnalogRead analog_controls[];

// initialize the ReponsiveAnalogRead objects for muxer controls
extern ResponsiveAnalogRead mux_read;

// initialize the ReponsiveAnalogRead objects for volume pot
extern ResponsiveAnalogRead volPot;

// initialize the CVs
extern ResponsiveAnalogRead cv_controls[];

// initialize the bounce objects
extern Bounce digital_button[];

extern Bounce digital_trigger[];

const int NB_ENCODER = 2;
extern Encoder encoders_knob[];

FLASHMEM inline void setup_hardware_controls()
{
  // loop to configure input pins and internal pullup resisters for digital section
  for (int i = 0; i < BUTTON_PINS; i++)
  {
    pinMode(BUTTONS[i], INPUT_PULLUP);
  }

  for (int i = 0; i < TRIGGER_PINS; i++)
  {
    pinMode(TRIGGERS[i], INPUT_PULLUP);
  }

  // Init muxer pins
  pinMode(MS0, OUTPUT);
  pinMode(MS1, OUTPUT);
  pinMode(MS2, OUTPUT);
  pinMode(MS3, OUTPUT);
};

#endif
