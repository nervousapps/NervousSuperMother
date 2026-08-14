#ifndef InputTypes_h
#define InputTypes_h

#include "Arduino.h"

typedef void (*PressCallback)(byte);
typedef void (*LongPressCallback)(byte);
typedef void (*DoublePressCallback)(byte);
typedef void (*SwitchChangeCallback)(byte, bool);
typedef void (*MuxControlChangeCallback)(byte, unsigned int, int);
typedef void (*EncoderChangeCallback)(byte, long);
typedef void (*FallingTriggerCallback)(byte);
typedef void (*RisingTriggerCallback)(byte);
typedef void (*CVChangeCallback)(byte, unsigned int, int);
typedef void (*VolChangeCallback)(float);

#endif
