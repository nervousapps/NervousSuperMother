#ifndef NSG_AUDIO_PEAK_METER_H
#define NSG_AUDIO_PEAK_METER_H

// ============================================================
// PEAK METER — post-mix output peak, computed in the audio callback.
//
// The T41 used two AudioAnalyzePeak objects on the master output; the
// libDaisy callback has no object graph, so the meter is plain state:
// per-channel peak hold with a slow exponential decay, updated once per
// audio block. The UI (Phase 4) reads Left()/Right() (0..1) and scales
// for its display (the T41 UI multiplied by 100 for the 20-cell meter).
//
// Decay: the hold falls by kDecayPerBlock toward zero when a block's peak
// is below it. 0.994 per 48-sample block at 48 kHz is a ~1.3 s time
// constant to -40 dB — close to the AudioAnalyzePeak feel the T41 UI was
// tuned against.
// ============================================================

#include <stdint.h>
#include <math.h>

namespace nsg {
namespace audio {

class PeakMeter {
public:
  static const float kDecayPerBlock;

  void Reset() {
    holdL_ = 0.0f;
    holdR_ = 0.0f;
  }

  // One audio block (mono-pair). Tracks the max absolute sample per
  // channel, decaying between blocks.
  void Update(const float *blockL, const float *blockR, uint32_t n) {
    float peakL = 0.0f;
    float peakR = 0.0f;
    for (uint32_t i = 0; i < n; i++) {
      float a = fabsf(blockL[i]);
      float b = fabsf(blockR[i]);
      if (a > peakL)
        peakL = a;
      if (b > peakR)
        peakR = b;
    }
    holdL_ = (peakL > holdL_) ? peakL : holdL_ * kDecayPerBlock;
    holdR_ = (peakR > holdR_) ? peakR : holdR_ * kDecayPerBlock;
  }

  float Left() const { return holdL_; }
  float Right() const { return holdR_; }

private:
  float holdL_ = 0.0f;
  float holdR_ = 0.0f;
};

// kDecayPerBlock is defined once in AudioEngine.cpp (single definition).

} // namespace audio
} // namespace nsg

#endif // NSG_AUDIO_PEAK_METER_H