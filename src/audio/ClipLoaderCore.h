#ifndef NSG_AUDIO_CLIP_LOADER_CORE_H
#define NSG_AUDIO_CLIP_LOADER_CORE_H

// ============================================================
// CLIP LOADER CORE — the WavClipLoader conversion DSP, ported for the
// Daisy engine (Phase 2).
//
// Pure state + math (no FatFS, no libDaisy): the T41 WavClipLoader's
// conversion lifts 1:1 — stereo -> mono downmix, 8/16-bit decode, software
// resample to the engine rate with linear interpolation, the one-pole DC
// blocker (~7 Hz; keeps DC out of the clip AND out of the reverb comb
// filters, whose DC gain is ~1/(1-feedback)), output clamping and the
// zero-pad to a whole number of clip blocks.
//
// The target wrapper (src/audio/ClipLoader.h) owns the file: it parses the
// header with libDaisy's WavParser, validates the format (PCM 8/16-bit,
// 1-2 channels — the same acceptance the T41 loader had) and feeds raw
// bytes in 512-byte chunks so a load never blocks the control loop.
//
// Differences from the Teensy original, all deliberate:
//   - The clip buffer is a plain int16 sample array in SDRAM; lengths are
//     in SAMPLES. The T41 counted 128-sample blocks (AUDIO_RECORD_CLIP_MAX_LENGTH
//     = 7600 blocks ~ 22 s); the parity cap is kept: kClipMaxBlocks below.
//   - The resample phase accumulator is float instead of integer. The T41
//     used integer phase += AUDIO_SAMPLE_RATE_EXACT; the engine rate
//     (48000) is exactly representable and the accumulator stays below
//     one input frame's worth of rate, so there is no drift and no
//     precision concern.
// ============================================================

#include <stdint.h>
#include <string.h>

namespace nsg {
namespace audio {

// Clip capacity, Teensy parity: AUDIO_RECORD_CLIP_MAX_LENGTH was 7600
// 128-sample blocks (~22 s, ~1.95 MB per clip). The Seed3 has 64 MB
// SDRAM — 4 clips at the parity cap are ~7.8 MB; raising the cap is a
// one-constant change when there is demand (noted headroom, plan §4).
#define kClipBlockSamples 128
#define kClipMaxBlocks 7600
#define kClipMaxSamples (kClipMaxBlocks * kClipBlockSamples)

class ClipLoaderCore {
public:
  // Largest chunk Feed() processes per slice (the T41 read 512 bytes per
  // update(); larger chunks are sliced internally).
  static const uint32_t kFeedSlice = 512;

  // Start a conversion. `output` must hold `capacitySamples` int16 samples;
  // `engineRate` is the playback sample rate the clip is resampled to.
  void Begin(uint16_t channels, uint16_t bitsPerSample, uint32_t fileSampleRate,
             int16_t *output, uint32_t capacitySamples, float engineRate) {
    output_ = output;
    capacity_ = capacitySamples;
    channels_ = channels;
    bitsPerSample_ = bitsPerSample;
    fileRate_ = (float)fileSampleRate;
    engineRate_ = engineRate;
    frameBytes_ = (uint8_t)(channels_ * (bitsPerSample_ / 8));
    outputCount_ = 0;
    phase_ = 0.0f;
    lastSample_ = 0;
    dcX_ = 0.0f;
    dcY_ = 0.0f;
    carryCount_ = 0;
    finished_ = false;
    succeeded_ = false;
    capacityHit_ = false;
  }

  // Feed raw file bytes (any length; odd partial frames are carried to the
  // next call). Returns false once the output capacity is reached — the
  // caller stops feeding and calls Finish().
  bool Feed(const uint8_t *bytes, uint32_t len) {
    if (finished_)
      return false;
    while (len > 0) {
      uint32_t slice = (len > kFeedSlice) ? kFeedSlice : len;
      FeedSlice(bytes, slice);
      if (capacityHit_)
        return false;
      bytes += slice;
      len -= slice;
    }
    return !finished_;
  }

  // End the conversion. `dataComplete` tells the core every data byte was
  // consumed (the file wrapper knows; the core only sees bytes). Success =
  // all data consumed with no partial-frame carry left, or the capacity
  // filled up first (the T41 treated both as success). Zero-pads the tail
  // to a whole number of clip blocks.
  void Finish(bool dataComplete) {
    if (finished_)
      return;
    bool complete = capacityHit_ || (dataComplete && carryCount_ == 0);
    succeeded_ = complete && outputCount_ > 0;
    if (succeeded_) {
      uint32_t padded = lengthBlocks() * kClipBlockSamples;
      while (outputCount_ < padded && outputCount_ < capacity_)
        output_[outputCount_++] = 0;
    }
    finished_ = true;
  }

  bool isFinished() const { return finished_; }
  bool wasSuccessful() const { return succeeded_; }
  uint32_t lengthSamples() const { return outputCount_; }
  uint32_t lengthBlocks() const {
    return (outputCount_ + kClipBlockSamples - 1) / kClipBlockSamples;
  }
  // True when a partial frame is waiting for the next Feed() (the T41
  // loader's carryCount; the wrapper uses it for the EOF success check).
  bool hasCarry() const { return carryCount_ != 0; }

private:
  // One slice: prepend the carry, convert whole frames, keep the tail.
  void FeedSlice(const uint8_t *bytes, uint32_t len) {
    uint32_t total = carryCount_ + len; // <= 3 + 512, fits scratch_
    memcpy(scratch_, carry_, carryCount_);
    memcpy(scratch_ + carryCount_, bytes, len);

    uint32_t completeBytes = total - (total % frameBytes_);
    for (uint32_t o = 0; o < completeBytes; o += frameBytes_) {
      if (!ConvertFrame(scratch_ + o)) {
        // Capacity reached: drop the carry, latch, stop.
        carryCount_ = 0;
        capacityHit_ = true;
        return;
      }
    }
    uint32_t rest = total - completeBytes;
    if (rest > 0)
      memmove(carry_, scratch_ + completeBytes, rest);
    carryCount_ = (uint8_t)rest;
  }

  // Decode + downmix one frame, resample + DC-block it into the output.
  // Returns false when the output capacity is reached.
  bool ConvertFrame(const uint8_t *frame) {
    int32_t s;
    if (bitsPerSample_ == 16) {
      int32_t left = (int16_t)(frame[0] | ((uint16_t)frame[1] << 8));
      if (channels_ == 2) {
        int32_t right = (int16_t)(frame[2] | ((uint16_t)frame[3] << 8));
        s = (left + right) / 2; // stereo -> mono downmix
      } else {
        s = left;
      }
    } else {
      int32_t left = (int)frame[0] - 128;
      if (channels_ == 2) {
        int32_t right = (int)frame[1] - 128;
        s = (left + right) / 2;
      } else {
        s = left;
      }
      s = s << 8; // 8-bit -> 16-bit
    }

    // Resample with linear interpolation between the previous and current
    // frame (nearest-neighbour aliased when downsampling — the T41 floor,
    // ADR-0005 keeps it for the clip path).
    phase_ += engineRate_;
    while (phase_ >= fileRate_) {
      if (outputCount_ >= capacity_)
        return false;
      float frac = (phase_ - fileRate_) / engineRate_;
      float interp =
          (float)lastSample_ + ((float)s - (float)lastSample_) * frac;
      // One-pole DC block (~7 Hz at 48 kHz): keeps DC out of the clip and
      // out of the reverb comb filters.
      dcY_ = interp - dcX_ + 0.999f * dcY_;
      dcX_ = interp;
      int32_t v = (int32_t)dcY_;
      if (v > 32767)
        v = 32767;
      if (v < -32768)
        v = -32768;
      output_[outputCount_++] = (int16_t)v;
      phase_ -= fileRate_;
    }
    lastSample_ = (int16_t)s;
    return true;
  }

  int16_t *output_ = nullptr;
  uint32_t capacity_ = 0;
  uint32_t outputCount_ = 0;
  uint16_t channels_ = 0;
  uint16_t bitsPerSample_ = 0;
  uint8_t frameBytes_ = 0;
  float fileRate_ = 0.0f;
  float engineRate_ = 48000.0f;
  float phase_ = 0.0f;
  int16_t lastSample_ = 0;
  float dcX_ = 0.0f;
  float dcY_ = 0.0f;
  uint8_t scratch_[kFeedSlice + 4] = {};
  uint8_t carry_[4] = {};
  uint8_t carryCount_ = 0;
  bool finished_ = true;
  bool succeeded_ = false;
  bool capacityHit_ = false;
};

} // namespace audio
} // namespace nsg

#endif // NSG_AUDIO_CLIP_LOADER_CORE_H