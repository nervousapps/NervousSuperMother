#ifndef NSG_AUDIO_CLIP_PLAYER_CORE_H
#define NSG_AUDIO_CLIP_PLAYER_CORE_H

// ============================================================
// CLIP PLAYER CORE — the AudioPlayClip DSP, ported for the Daisy engine.
//
// Pure state + math (no Audio.h, no seqlock, no libDaisy): the T41
// AudioPlayClip::update() logic lifts 1:1 — linear interpolation for
// speed != 1, the speed-1 block-copy fast path, crossfade looping, reverse
// playback (start above end), the ~1-block attack / ~2-block release
// envelope and the loop/one-shot endpoint handling.
//
// Differences from the Teensy original, all deliberate:
//   - The clip buffer is a plain int16 sample array (SDRAM) instead of a
//     chain of 128-sample audio_block_t; positions are in SAMPLES, not
//     blocks. The trajectory math is identical for any block size (the T41
//     advanced one "block" of 128 samples per call; here `n` samples are
//     rendered per call and the position advances by n * speed * dir).
//   - int16 clips come out normalized (/32768) because the libDaisy
//     callback works in float [-1, 1].
//   - State is split in two: everything the control loop mutates arrives
//     as a ClipPlayerSnapshot (the AudioPlayClip facade protects it with a
//     seqlock + a command ring); position/envelope/releasing/playing live
//     here, owned by the audio callback alone. The T41 used
//     __disable_irq() around the same mutations.
//   - The T41's speed != 1 crossfade branch was dead code (the generic
//     interpolation loop overwrote its output unconditionally), so
//     crossfade looping was a speed-1 feature there too; the port keeps
//     that behavior without the dead loop.
//
// Envelope ramps keep the T41 per-sample rates: +1/128 per sample on
// attack (~2.9 ms at 44.1 kHz, ~2.7 ms at 48 kHz), -0.5/128 on release.
// ============================================================

#include <math.h>
#include <stdint.h>
#include <string.h>

namespace nsg {
namespace audio {

// Commands the control side queues for the audio side (consumed at the
// next Process() call; see AudioPlayClip for the SPSC ring).
enum ClipCommand : uint8_t {
  CMD_NONE = 0,
  CMD_PLAY,    // start from the sample start point, attack ramp from 0
  CMD_STOP,    // fade out (~2 blocks) instead of cutting to silence
  CMD_NOTE_OFF, // stop looping, play to the end
  CMD_SET_CLIP, // new buffer: reset the play position
};

// Control-side state snapshot (one consistent view per audio block).
struct ClipPlayerSnapshot {
  const int16_t *clip = nullptr;
  uint32_t clipLength = 0; // samples
  float speed = 1.0f;
  uint32_t startPoint = 0;
  uint32_t endPoint = 0;
  uint32_t loopStartPoint = 0;
  uint32_t loopEndPoint = 0;
  float crossFade = 0.0f; // ratio of the loop region that crossfades
  uint32_t crossFadeLength = 0; // samples: (loopEnd - loopStart) * crossFade
  bool isLoop = false;
};

// Clamp a sample index into [0, totalSamples-1]; returns 0 when the clip is
// empty. Prevents out-of-bounds reads past the end of the clip buffer (the
// T41 fix for PSRAM garbage in the sample output).
inline int clampSampleIndex(int idx, int totalSamples) {
  if (totalSamples <= 0)
    return 0;
  if (idx < 0)
    return 0;
  if (idx > totalSamples - 1)
    return totalSamples - 1;
  return idx;
}

class ClipPlayerCore {
public:
  // Render `n` samples of mono float output from the clip.
  void Process(const ClipPlayerSnapshot &snap, float *out, uint32_t n) {
    // Commands first: they may reset the position/envelope this very block.
    // (The facade applies them through ApplyCommand before Process.)
    if (snap.clip == nullptr) {
      // No clip: silence (the T41 update() simply returned).
      memset(out, 0, n * sizeof(float));
      return;
    }
    if (!playing_ && !releasing_) {
      memset(out, 0, n * sizeof(float));
      return;
    }

    // Infer direction from the active region: start above end means reverse.
    // speed stays a positive magnitude; dir carries the sign.
    bool reverse =
        (snap.isLoop && noteOn_) ? (snap.loopStartPoint > snap.loopEndPoint)
                                 : (snap.startPoint > snap.endPoint);
    float dir = reverse ? -1.0f : 1.0f;
    int totalSamples = (int)snap.clipLength;
    const int16_t *clip = snap.clip;

    if (!playing_) {
      // Releasing: hold the last position so the fade-out stays continuous.
      int base = clampSampleIndex((int)position_, totalSamples);
      for (uint32_t i = 0; i < n; i++) {
        int idx = clampSampleIndex(base + (int)i, totalSamples);
        out[i] = (float)clip[idx] / 32768.0f;
      }
    } else if (snap.speed == 1.0f) {
      if (!reverse && snap.isLoop && snap.crossFade != 0.0f &&
          (float)position_ >= (float)snap.loopEndPoint -
                                  (float)snap.crossFadeLength) {
        // Crossfade looping (speed 1): blend the region one crossfade-length
        // before the loop end into the region approaching it.
        float frac = ((float)snap.loopEndPoint - position_) /
                     (float)snap.crossFadeLength;
        int currentFade = (int)position_ - (int)snap.crossFadeLength;
        if (currentFade < 0)
          currentFade = 0; // guard: loop shorter than the crossfade region
        for (uint32_t i = 0; i < n; i++) {
          int idx = clampSampleIndex((int)position_ + (int)i, totalSamples);
          int idxFade = clampSampleIndex(currentFade + (int)i, totalSamples);
          out[i] = ((1.0f - frac) * (float)clip[idx] +
                    frac * (float)clip[idxFade]) /
                   32768.0f;
        }
      } else if (reverse) {
        // Reverse playback: read the region backwards.
        for (uint32_t i = 0; i < n; i++) {
          int idx =
              clampSampleIndex((int)position_ + (int)(n - 1 - i), totalSamples);
          out[i] = (float)clip[idx] / 32768.0f;
        }
      } else {
        // Forward at unity: straight copy.
        int base = clampSampleIndex((int)position_, totalSamples);
        for (uint32_t i = 0; i < n; i++) {
          int idx = clampSampleIndex(base + (int)i, totalSamples);
          out[i] = (float)clip[idx] / 32768.0f;
        }
      }
      position_ += (float)n * dir;
    } else {
      // speed != 1: linear interpolation between neighbouring samples.
      // (The T41 crossfade branch here was dead code — see header note.)
      for (uint32_t i = 0; i < n; i++) {
        float pos = position_ + (float)i * snap.speed * dir;
        int posPrev = clampSampleIndex((int)floorf(pos), totalSamples);
        int posNext = clampSampleIndex(posPrev + 1, totalSamples);
        float frac = (posNext == posPrev) ? 0.0f : (pos - (float)posPrev);
        out[i] = ((1.0f - frac) * (float)clip[posPrev] +
                  frac * (float)clip[posNext]) /
                 32768.0f;
      }
      position_ += (float)n * snap.speed * dir;
    }

    // Attack/release envelope, applied per sample to avoid clicks.
    if (playing_) {
      for (uint32_t i = 0; i < n; i++) {
        out[i] *= envelope_;
        envelope_ += 1.0f / 128.0f; // ~1 block attack
        if (envelope_ > 1.0f)
          envelope_ = 1.0f;
      }
    } else {
      for (uint32_t i = 0; i < n; i++) {
        out[i] *= envelope_;
        envelope_ -= 0.5f / 128.0f; // ~2 block release
        if (envelope_ < 0.0f) {
          envelope_ = 0.0f;
          releasing_ = false;
        }
      }
    }

    // Loop and end points (only while playing).
    if (playing_) {
      if (snap.isLoop && noteOn_) {
        if (!reverse) {
          if (position_ >= (float)snap.loopEndPoint)
            position_ = (float)snap.loopStartPoint;
        } else {
          if (position_ <= (float)snap.loopEndPoint)
            position_ = (float)snap.loopStartPoint;
        }
      } else {
        // End of one-shot playback: fade out instead of cutting to silence.
        if (!reverse) {
          if (position_ >= (float)snap.endPoint ||
              position_ >= (float)snap.clipLength) {
            playing_ = false;
            releasing_ = true;
          }
        } else {
          if (position_ <= (float)snap.endPoint) {
            playing_ = false;
            releasing_ = true;
          }
        }
      }
    }
  }

  // Apply one queued command (called by the facade before Process).
  void ApplyCommand(ClipCommand cmd, const ClipPlayerSnapshot &snap) {
    switch (cmd) {
    case CMD_PLAY:
      if (snap.clip == nullptr)
        return; // the T41 printed an error and ignored play() without a clip
      playing_ = true;
      noteOn_ = true;
      position_ = (float)snap.startPoint;
      envelope_ = 0.0f; // attack ramp avoids the start click
      releasing_ = false;
      break;
    case CMD_STOP:
      if (playing_)
        releasing_ = true;
      playing_ = false;
      noteOn_ = false;
      break;
    case CMD_NOTE_OFF:
      noteOn_ = false;
      break;
    case CMD_SET_CLIP:
      position_ = 0.0f;
      releasing_ = false;
      break;
    case CMD_NONE:
    default:
      break;
    }
  }

  // Audio-side state readers (control loop / UI).
  bool playing() const { return playing_; }
  float position() const { return position_; }

private:
  float position_ = 0.0f;  // play position in samples (float)
  float envelope_ = 1.0f;  // attack/release envelope, 0..1
  bool releasing_ = false; // fading out after stop / one-shot end
  bool playing_ = false;
  bool noteOn_ = false; // false = play to the end instead of looping
};

} // namespace audio
} // namespace nsg

#endif // NSG_AUDIO_CLIP_PLAYER_CORE_H