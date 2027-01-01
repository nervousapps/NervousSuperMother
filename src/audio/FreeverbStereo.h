#ifndef NSG_AUDIO_FREEVERB_STEREO_H
#define NSG_AUDIO_FREEVERB_STEREO_H

// ============================================================
// FREEVERB STEREO — the project's own freeverb, ported for the Daisy
// engine (Phase 2).
//
// DaisySP V1.0.0 ships no reverb at all (verified: Source/Effects has no
// Freeverb), so the migration keeps audio parity by porting the project's
// own DSP core — the stereo half of src/custom-objects/effect_freeverbf.cpp
// (Teensy audio library / Jezar's Freeverb) — instead of substituting a
// different algorithm.
//
// The port keeps the algorithm 1:1: 8 damped comb filters per channel
// summed into 4 series all-pass filters, the same coefficient mapping
// (roomsize -> comb feedback, damping -> comb low-pass mix), the same
// per-block coefficient lerp (anti-zipper, 0.05 per block) and the same
// ±1.0 output saturation the T41 got from sat16i().
//
// Sample-rate scaling: the T41 delay lengths are tuned for 44.1 kHz. The
// Seed3 engine runs 48 kHz (ADR-0005), so Init() scales every delay length
// by rate/44100 — the room size and decay TIME in seconds stay what the
// user hears, which is the parity that matters. At 44100 Hz the lengths are
// bit-identical to the original. Lengths are capped (kMaxCombLen/kMaxAllpassLen);
// the cap only binds above ~53 kHz, far beyond the engine rate.
//
// Float domain: the T41 version converted int16 blocks in/out (/32768 and
// *32768 + saturate); the libDaisy callback is float [-1, 1], so the core
// works in float directly and only the output clamp remains.
// ============================================================

#include <stdint.h>
#include <string.h>

#include "dev/sdram.h"

namespace nsg {
namespace audio {

class FreeverbStereo {
public:
  // Delay-line capacity. The largest T41 comb is 1640 samples at 44.1 kHz;
  // scaled to 48 kHz that is ~1786. The caps bind only above ~53 kHz.
  static const uint32_t kMaxCombLen = 2048;
  static const uint32_t kMaxAllpassLen = 768;

  // T41 delay lengths (44.1 kHz tuning), effect_freeverbf.h.
  // Defined in AudioEngine.cpp (single definition).
  static const uint32_t kCombLenBaseL[8];
  static const uint32_t kCombLenBaseR[8];
  static const uint32_t kAllpassLenBaseL[4];
  static const uint32_t kAllpassLenBaseR[4];

  FreeverbStereo() { Init(44100.0f); }

  // Configure for the engine sample rate and reset to the T41 defaults
  // (combs at the default feedback, dampers mid).
  void Init(float sampleRate) {
    InitScaled(sampleRate, 0.5f, 0.5f, false);
  }

  // Configure AND snap the coefficients to roomsize/damping (boot-time
  // restore from settings: the T41's initFxAudioObjects set the targets
  // before audio started; without the snap the engine would fade in from
  // the defaults on the first blocks).
  void Init(float sampleRate, float roomSize, float damping) {
    InitScaled(sampleRate, roomSize, damping, true);
  }

  // roomsize 0..1 -> comb feedback target. Port of the T41 mapping:
  // fb = (n * 9175.04 / 32768) + 22937 / 32768.
  void SetRoomSize(float n) {
    if (n > 1.0f)
      n = 1.0f;
    else if (n < 0.0f)
      n = 0.0f;
    feedbackTarget_ = (n * 9175.04f / 32768.0f) + 22937.0f / 32768.0f;
  }

  // damping 0..1 -> comb low-pass mix targets. Port of the T41 mapping:
  // x1 = n * 13107.2 / 32768, x2 = 1 - x1.
  void SetDamping(float n) {
    if (n > 1.0f)
      n = 1.0f;
    else if (n < 0.0f)
      n = 0.0f;
    damp1Target_ = n * 13107.2f / 32768.0f;
    damp2Target_ = 1.0f - damp1Target_;
  }

  // Process one stereo block. in/out are float [-1, 1]; the output is
  // clamped to ±1.0 (the T41 saturated at the int16 rails).
  void Process(const float *inL, const float *inR, float *outL, float *outR,
               uint32_t n) {
    // Lerp live comb coefficients toward their targets (anti-zipper).
    // Per block, like the T41's per-update() lerp.
    feedback_ += (feedbackTarget_ - feedback_) * 0.05f;
    damp1_ += (damp1Target_ - damp1_) * 0.05f;
    damp2_ += (damp2Target_ - damp2_) * 0.05f;

    for (uint32_t i = 0; i < n; i++) {
      float inputL = inL[i];
      float inputR = inR[i];
      float sumL = 0.0f;
      float sumR = 0.0f;

      for (int c = 0; c < 8; c++) {
        // Left comb
        Comb &cl = combL_[c];
        float bufout = cl.buf[cl.idx];
        sumL += bufout;
        cl.filter = bufout * damp2_ + cl.filter * damp1_;
        cl.buf[cl.idx] = inputL + cl.filter * feedback_;
        if (++cl.idx >= cl.len)
          cl.idx = 0;
        // Right comb
        Comb &cr = combR_[c];
        bufout = cr.buf[cr.idx];
        sumR += bufout;
        cr.filter = bufout * damp2_ + cr.filter * damp1_;
        cr.buf[cr.idx] = inputR + cr.filter * feedback_;
        if (++cr.idx >= cr.len)
          cr.idx = 0;
      }

      float outSampleL = sumL;
      float outSampleR = sumR;

      for (int a = 0; a < 4; a++) {
        // Left all-pass
        Allpass &al = allpassL_[a];
        float b = al.buf[al.idx];
        al.buf[al.idx] = outSampleL + (b / 2.0f);
        outSampleL = (b - outSampleL) / 2.0f;
        if (++al.idx >= al.len)
          al.idx = 0;
        // Right all-pass
        Allpass &ar = allpassR_[a];
        b = ar.buf[ar.idx];
        ar.buf[ar.idx] = outSampleR + (b / 2.0f);
        outSampleR = (b - outSampleR) / 2.0f;
        if (++ar.idx >= ar.len)
          ar.idx = 0;
      }

      // Output saturation, parity with the T41's sat16i(output * 32768, 0).
      outL[i] = clampUnit(outSampleL);
      outR[i] = clampUnit(outSampleR);
    }
  }

  // Test/diagnostic accessors.
  float debugFeedback() const { return feedback_; }
  // Normalized roomsize (0..1) corresponding to feedbackTarget_.
  float debugRoomSize() const {
    return (feedbackTarget_ - 22937.0f / 32768.0f) / (9175.04f / 32768.0f);
  }
  // Normalized damping (0..1) corresponding to damp1Target_.
  float debugDamping() const {
    return damp1Target_ / (13107.2f / 32768.0f);
  }
  uint32_t debugCombLen(int c) const { return combL_[c].len; }
  uint32_t debugAllpassLen(int a) const { return allpassL_[a].len; }

private:
  struct Comb {
    float *buf;              // points into SDRAM-backed storage
    uint32_t len = 0;
    uint32_t idx = 0;
    float filter = 0.0f;
  };
  struct Allpass {
    float *buf;              // points into SDRAM-backed storage
    uint32_t len = 0;
    uint32_t idx = 0;
  };

  static float clampUnit(float v) {
    if (v > 1.0f)
      return 1.0f;
    if (v < -1.0f)
      return -1.0f;
    return v;
  }

  static uint32_t scaledLen(uint32_t base, float sampleRate, uint32_t cap) {
    float len = (float)base * sampleRate / 44100.0f + 0.5f;
    if (len > (float)cap)
      return cap;
    if (len < 1.0f)
      return 1;
    return (uint32_t)len;
  }

  // Configure for the engine sample rate; defined out-of-line in
  // AudioEngine.cpp so it can wire the SDRAM-backed delay storage.
  void InitScaled(float sampleRate, float roomSize, float damping,
                  bool snap);

  Comb combL_[8];
  Comb combR_[8];
  Allpass allpassL_[4];
  Allpass allpassR_[4];

  // Live coefficients (audio side) + targets (control side; single aligned
  // float stores, atomic in practice on Cortex-M7 — the plan's guarantee).
  float damp1_ = 6553.0f / 32768.0f;
  float damp2_ = 26215.0f / 32768.0f;
  float feedback_ = 27524.0f / 32768.0f;
  float damp1Target_ = 6553.0f / 32768.0f;
  float damp2Target_ = 26215.0f / 32768.0f;
  float feedbackTarget_ = 27524.0f / 32768.0f;
};

// T41 delay lengths (44.1 kHz), effect_freeverbf.h AudioEffectFreeverbStereoFloat.
// Defined in AudioEngine.cpp.

// SDRAM-backed delay-line storage (defined in AudioEngine.cpp). Kept in
// SDRAM (64 MB), not DTCMRAM (128 KB).
extern float g_combLStorage[8][FreeverbStereo::kMaxCombLen];
extern float g_combRStorage[8][FreeverbStereo::kMaxCombLen];
extern float g_allpassLStorage[4][FreeverbStereo::kMaxAllpassLen];
extern float g_allpassRStorage[4][FreeverbStereo::kMaxAllpassLen];

} // namespace audio
} // namespace nsg

#endif // NSG_AUDIO_FREEVERB_STEREO_H