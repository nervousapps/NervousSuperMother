#ifndef NSG_ENCODER_READER_H
#define NSG_ENCODER_READER_H

// ============================================================
// ENCODER READER — 2 polling encoders + their push switches.
//
// Rotors: GPIO-polled quadrature (QuadratureCounter, 4 counts per detent on
// the PEC11R) feeding the ported T41 EncoderReader logic (EncoderQuantizer):
// deadzone wrap, %4 detent emit (callback gets abs(raw)/4), negative max =
// reversed range, setValue/setMaxValue with the ×4 raw encoding.
//
// Switches: the T41 ButtonReader timing ported verbatim (5 ms debounce,
// short press 30-500 ms on release, long press 800 ms while held, double
// press on the second falling edge within 300 ms). libDaisy's Switch class
// is not used — its period-based debounce does not carry the press timing
// semantics the menu needs.
// ============================================================

#include "EncoderCore.h"
#include "InputTypes.h"
#include "PinMap.h"

#include "daisy_seed.h"

#include <stdint.h>

namespace nsg {

class EncoderReader {
public:
  static constexpr uint8_t NUM_ENCODERS = 2;

  // ButtonReader timing constants (ms) — ported verbatim.
  static constexpr uint32_t DOUBLE_PRESS_TIME_MAX = 300;
  static constexpr uint32_t SHORT_PRESS_TIME_MIN = 30; // debounce eats quick taps
  static constexpr uint32_t SHORT_PRESS_TIME_MAX = 500;
  static constexpr uint32_t LONG_PRESS_TIME = 800;
  static constexpr uint32_t DEBOUNCE_MS = 5;

  struct Pins {
    daisy::Pin a, b, sw;
  };

  void init(const Pins (&pins)[NUM_ENCODERS]) {
    uint32_t now = daisy::System::GetNow();
    for (uint8_t i = 0; i < NUM_ENCODERS; i++) {
      a_[i].Init(pins[i].a, daisy::GPIO::Mode::INPUT, daisy::GPIO::Pull::PULLUP);
      b_[i].Init(pins[i].b, daisy::GPIO::Mode::INPUT, daisy::GPIO::Pull::PULLUP);
      sw_[i].Init(pins[i].sw, daisy::GPIO::Mode::INPUT, daisy::GPIO::Pull::PULLUP);
      // Seed the quadrature state with the power-on levels so the first
      // poll does not count a phantom step.
      quad_[i].state = (uint8_t)((a_[i].Read() ? 1 : 0) | (b_[i].Read() ? 2 : 0));
      pressed_[i] = sw_[i].Read(); // switches are active-low; true = down
      lastEdgeAt_[i] = now;
      fallingAt_[i] = now;
    }
  }

  // Poll both encoders; call once per control-loop pass (1 kHz).
  void update() {
    uint32_t now = daisy::System::GetNow();
    for (uint8_t i = 0; i < NUM_ENCODERS; i++) {
      // ---- rotor ----
      uint8_t levels =
          (uint8_t)((a_[i].Read() ? 1 : 0) | (b_[i].Read() ? 2 : 0));
      quad_[i].update(levels);
      quantizers_[i].accumulate(quad_[i].count);
      quad_[i].count = 0;
      int32_t detents = 0;
      if (quantizers_[i].read(detents) && callbacks_[i] != nullptr)
        callbacks_[i](i, detents);

      // ---- switch (ported ButtonReader.read()) ----
      // The T41 used elapsedMillis (ms since the last falling edge); the
      // same clock here is `now - fallingAt_`, which keeps counting across
      // the release so the double-press window spans both releases.
      bool down = !sw_[i].Read(); // active-low
      bool edgeDown = false, edgeUp = false;
      if (down != pressed_[i] && (now - lastEdgeAt_[i]) >= DEBOUNCE_MS) {
        lastEdgeAt_[i] = now;
        edgeDown = down;
        edgeUp = !down;
        pressed_[i] = down;
        if (switchCallbacks_[i] != nullptr)
          switchCallbacks_[i](i, down); // the T41 SwitchReader seam
      }
      uint32_t pressMs = now - fallingAt_[i];
      if (edgeDown) {
        if (previousPress_[i] && pressMs <= DOUBLE_PRESS_TIME_MAX) {
          doublePressFired_[i] = true;
          if (doublePressCallbacks_[i] != nullptr)
            doublePressCallbacks_[i](i);
        }
        fallingAt_[i] = now; // restart the press clock (elapsedMillis = 0)
        held_[i] = true;
        previousPress_[i] = true;
      }
      if (edgeUp) {
        if (!doublePressFired_[i] && pressMs > SHORT_PRESS_TIME_MIN &&
            pressMs < SHORT_PRESS_TIME_MAX) {
          if (pressCallbacks_[i] != nullptr)
            pressCallbacks_[i](i);
        }
        held_[i] = false;
        doublePressFired_[i] = false;
      }
      if (held_[i] && pressMs >= LONG_PRESS_TIME) {
        if (longPressCallbacks_[i] != nullptr)
          longPressCallbacks_[i](i);
        held_[i] = false;
      }
    }
  }

  // ---- encoder contract (same units as the T41 facade) ----

  void setMaxValue(uint8_t index, int32_t detentMax) {
    if (index < NUM_ENCODERS)
      quantizers_[index].setMaxValue(detentMax);
  }
  void setValue(uint8_t index, int32_t detentValue) {
    if (index < NUM_ENCODERS)
      quantizers_[index].setValue(detentValue);
  }

  void setHandler(uint8_t index, EncoderChangeCallback fptr) {
    if (index < NUM_ENCODERS)
      callbacks_[index] = fptr;
  }
  void setPressHandler(uint8_t index, PressCallback fptr) {
    if (index < NUM_ENCODERS)
      pressCallbacks_[index] = fptr;
  }
  void setLongPressHandler(uint8_t index, LongPressCallback fptr) {
    if (index < NUM_ENCODERS)
      longPressCallbacks_[index] = fptr;
  }
  void setDoublePressHandler(uint8_t index, DoublePressCallback fptr) {
    if (index < NUM_ENCODERS)
      doublePressCallbacks_[index] = fptr;
  }
  void setSwitchHandler(uint8_t index, SwitchChangeCallback fptr) {
    if (index < NUM_ENCODERS)
      switchCallbacks_[index] = fptr;
  }

private:
  daisy::GPIO a_[NUM_ENCODERS];
  daisy::GPIO b_[NUM_ENCODERS];
  daisy::GPIO sw_[NUM_ENCODERS];
  QuadratureCounter quad_[NUM_ENCODERS];
  EncoderQuantizer quantizers_[NUM_ENCODERS];
  EncoderChangeCallback callbacks_[NUM_ENCODERS] = {};
  PressCallback pressCallbacks_[NUM_ENCODERS] = {};
  LongPressCallback longPressCallbacks_[NUM_ENCODERS] = {};
  DoublePressCallback doublePressCallbacks_[NUM_ENCODERS] = {};
  SwitchChangeCallback switchCallbacks_[NUM_ENCODERS] = {};

  bool pressed_[NUM_ENCODERS] = {};       // debounced level (true = down)
  bool held_[NUM_ENCODERS] = {};          // between falling edge and release/long
  bool previousPress_[NUM_ENCODERS] = {}; // seen a press since last release
  bool doublePressFired_[NUM_ENCODERS] = {};
  uint32_t fallingAt_[NUM_ENCODERS] = {}; // the elapsedMillis clock base
  uint32_t lastEdgeAt_[NUM_ENCODERS] = {};
};

} // namespace nsg

#endif // NSG_ENCODER_READER_H
