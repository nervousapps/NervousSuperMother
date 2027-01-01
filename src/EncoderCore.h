#ifndef NSG_ENCODER_CORE_H
#define NSG_ENCODER_CORE_H

// ============================================================
// ENCODER CORE — pure quadrature decode + detent quantization.
//
// The T41 used the PJRC Encoder library: a raw count that advances 4
// state-steps per detent, and EncoderReader quantized with `% 4` (callback
// value = abs(raw)/4), wrapped over [0, max] with a 2-raw-step deadzone and
// supported reversed ranges via a negative max. This core reproduces all of
// it without any hardware dependency so it stays host-tested:
//
//   - QuadratureCounter: gray-code state machine over A/B, +1 per valid
//     transition (4 per detent on the PEC11R), halting on illegal jumps.
//   - EncoderQuantizer: the ported read() logic — deadzone wrap, %4 emit,
//     setMaxValue/setValue with the ×4 raw encoding.
//
// Target wiring lives in lib/NervousSuperGirl/EncoderReader.h.
// ============================================================

#include <stdint.h>

namespace nsg {

// ---- quadrature decoder (4 counts per detent) ---------------------------

struct QuadratureCounter {
  // Last seen A/B levels (bit0 = A, bit1 = B); init to 0 = both low.
  uint8_t state = 0;
  int32_t count = 0;

  // Feed one A/B sample (bit0 = A, bit1 = B). Valid gray-code transitions
  // move one quadrant at a time and accumulate ±1; a two-quadrant jump
  // (illegal / missed states) re-synchronizes without counting.
  void update(uint8_t abLevels) {
    static const int8_t kTransition[16] = {
        0, // 00 -> 00
        +1, // 00 -> 01 (B)
        -1, // 00 -> 10 (A)
        0,  // 00 -> 11 (illegal)
        -1, // 01 -> 00
        0,  // 01 -> 01
        0,  // 01 -> 10 (illegal)
        +1, // 01 -> 11
        +1, // 10 -> 00
        0,  // 10 -> 01 (illegal)
        0,  // 10 -> 10
        -1, // 10 -> 11
        0,  // 11 -> 00 (illegal)
        -1, // 11 -> 01
        +1, // 11 -> 10
        0,  // 11 -> 11
    };
    if (abLevels == state)
      return;
    count += kTransition[(state << 2) | abLevels];
    state = abLevels;
  }
};

// ---- the ported T41 EncoderReader logic ----------------------------------

struct EncoderQuantizer {
  static constexpr int32_t DEADZONE = 2; // raw steps past the range end

  int32_t value = 0;       // raw count (last read)
  int32_t previous = -999; // forces the first emit
  int32_t maxValue = 0;    // detents × 4; negative = reversed range

  // Program the range in DETENTS (the reader's public unit), raw = ×4.
  void setMaxValue(int32_t detentMax) { maxValue = detentMax * 4; }

  // Jump the raw position to `detentValue` (respects reversed ranges).
  void setValue(int32_t detentValue) {
    value = (maxValue < 0) ? -(detentValue * 4) : (detentValue * 4);
  }

  // Absorb one raw increment from the quadrature decoder (already ±1
  // per valid transition), applying the ported wrap/deadzone behavior.
  void accumulate(int32_t increment) { value += increment; }

  // Run the ported read() over the current raw count. Returns true and
  // writes `detentsOut` when a new detent (raw % 4 == 0) is reached.
  bool read(int32_t &detentsOut) {
    int32_t v = value;
    if (maxValue < 0) {
      if (v < maxValue - DEADZONE) {
        v = 0;
      } else if (v > DEADZONE) {
        v = maxValue;
      }
    } else {
      if (v > maxValue + DEADZONE) {
        v = 0;
      } else if (v < -DEADZONE) {
        v = maxValue;
      }
    }
    value = v;
    if (v % 4 == 0 && v != previous) {
      previous = v;
      // The T41 callback receives abs(raw)/4 — a position, so reversed
      // ranges (negative raw) still report 0..max moving backwards.
      detentsOut = (v < 0) ? -v / 4 : v / 4;
      return true;
    }
    return false;
  }
};

} // namespace nsg

#endif // NSG_ENCODER_CORE_H
