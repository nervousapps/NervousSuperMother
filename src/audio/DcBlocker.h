#ifndef NSG_AUDIO_DC_BLOCKER_H
#define NSG_AUDIO_DC_BLOCKER_H

// ============================================================
// DC BLOCKER — one-pole high-pass for the line input.
//
// The T41 ran the SGTL5000's ADC high-pass filter
// (sgtl5000_1.adcHighPassFilterEnable()) so DC from the line input could
// not build up in the reverb comb filters (DC gain ~1/(1-feedback)) and
// appear as an offset at the output. The Seed3 codec path has no
// equivalent software switch in libDaisy, so the engine blocks DC in the
// callback instead — same one-pole ~7 Hz shape the clip loader uses.
//
//   y[n] = x[n] - x[n-1] + 0.999 * y[n-1]
//
// Pure state + math; host-tested in test/test_audio_utils.
// ============================================================

#include <stdint.h>

namespace nsg {
namespace audio {

class DcBlocker {
public:
  static const float kPole;

  void Reset() {
    xPrev_ = 0.0f;
    y_ = 0.0f;
  }

  // Process one block in place (x and y may be the same buffer).
  void Process(float *block, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) {
      float x = block[i];
      float y = x - xPrev_ + kPole * y_;
      xPrev_ = x;
      y_ = y;
      block[i] = y;
    }
  }

  float operator()(float x) {
    float y = x - xPrev_ + kPole * y_;
    xPrev_ = x;
    y_ = y;
    return y;
  }

private:
  float xPrev_ = 0.0f;
  float y_ = 0.0f;
};

// kPole is defined once in AudioEngine.cpp (single definition).

} // namespace audio
} // namespace nsg

#endif // NSG_AUDIO_DC_BLOCKER_H