#ifndef NSG_INPUT_TYPES_H
#define NSG_INPUT_TYPES_H

// ============================================================
// INPUT CALLBACK TYPES — the NervousSuperGirl readers.
//
// Daisy equivalents of the T41 InputTypes.h: byte -> uint8_t, raw ADC
// counts -> normalized 0..1 floats (libDaisy GetFloat domain). The reader
// semantics (hysteresis, debounce, 4-detent quantization) live in the
// readers/cores, not here.
// ============================================================

#include <stdint.h>

namespace nsg {

typedef void (*MuxControlChangeCallback)(uint8_t controlIndex, float normalized);
typedef void (*CVChangeCallback)(uint8_t cvIndex, float normalized);
typedef void (*VolChangeCallback)(float normalized);
typedef void (*EncoderChangeCallback)(uint8_t encoderIndex, long value);
// Debounced state change of an encoder push switch (true = pressed).
typedef void (*SwitchChangeCallback)(uint8_t index, bool state);
// Logical gate state for CV jacks in trigger role: true = gate asserted
// (the conditioned ADC voltage is below the threshold).
typedef void (*CVGateCallback)(uint8_t cvIndex, bool gate);
typedef void (*PressCallback)(uint8_t index);
typedef void (*LongPressCallback)(uint8_t index);
typedef void (*DoublePressCallback)(uint8_t index);

} // namespace nsg

#endif // NSG_INPUT_TYPES_H
