#ifndef NSG_AUDIO_STREAM_RESAMPLER_H
#define NSG_AUDIO_STREAM_RESAMPLER_H

// ============================================================
// STREAM RESAMPLER — the SD stream path's rate conversion (ADR-0005).
//
// The engine runs 48 kHz (libDaisy v9 exposes no 44.1 kHz) while the SD
// WAV library is 44.1 kHz. libDaisy's WavPlayer does not resample, but it
// DOES interpolate: Stream() advances its read position by the playback
// speed ratio every output sample and linearly interpolates between the
// two neighbouring input samples. That is exactly a polyphase-free
// resampler when the ratio is set to fileRate / engineRate:
//
//   ratio = 44100 / 48000 = 0.91875  ->  every output sample consumes
//   0.91875 input samples, so 1 s of 44.1 kHz content (44100 frames) is
//   stretched across 48000 output samples — pitch-correct.
//
// Linear interpolation is the documented quality floor (ADR-0005: "linear
// interpolation is the floor; the T41 players had no resampling at all,
// so this is a strict improvement for 44.1 kHz content"). Files already
// at the engine rate get ratio 1.0 and pass through untouched.
//
// This module is the ratio computation + the policy in one place, so the
// stream players never hand-roll the math. (WavPlayer's own speed setter
// is the mechanism; see SdStreamPlayer usage in AudioEngine.)
// ============================================================

#include <stdint.h>

namespace nsg {
namespace audio {

// Playback-speed ratio for streaming a `fileRate` Hz file on a
// `engineRate` Hz engine: input frames consumed per output sample.
// Returns 1.0 for a zero/unknown file rate (fail-safe: play at engine
// rate rather than stall).
inline float streamResampleRatio(uint32_t fileRate, uint32_t engineRate) {
  if (fileRate == 0 || engineRate == 0)
    return 1.0f;
  return (float)fileRate / (float)engineRate;
}

} // namespace audio
} // namespace nsg

#endif // NSG_AUDIO_STREAM_RESAMPLER_H