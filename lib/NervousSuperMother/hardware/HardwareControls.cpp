#include "Arduino.h"
#include <ResponsiveAnalogRead.h>
#include <Bounce.h>
#include <Encoder.h>
#include "pins.h"
#include "HardwareControls.h"

// Global hardware control objects - defined here, injected into readers via NervousSuperMother
ResponsiveAnalogRead analog_controls[] = {
    {ANALOG_CONTROL[0], true},
    {ANALOG_CONTROL[1], true},
    {ANALOG_CONTROL[2], true}};

ResponsiveAnalogRead mux_read(MZ, true);
ResponsiveAnalogRead volPot(VOLPIN, true);

ResponsiveAnalogRead cv_controls[] = {
    {CVs[0], true},
    {CVs[1], true},
    {CVs[2], true},
    {CVs[3], true}};

Bounce digital_button[] = {
    Bounce(BUTTONS[0], BOUNCE_TIME),
    Bounce(BUTTONS[1], BOUNCE_TIME)};

Bounce digital_trigger[] = {
    Bounce(TRIGGERS[0], BOUNCE_TIME),
    Bounce(TRIGGERS[1], BOUNCE_TIME)};

Encoder encoders_knob[] = {
    Encoder(ENC1_2, ENC1_1),
    Encoder(ENC2_1, ENC2_2)};