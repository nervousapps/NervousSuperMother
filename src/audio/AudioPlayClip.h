#ifndef NSG_AUDIO_PLAY_CLIP_H
#define NSG_AUDIO_PLAY_CLIP_H

// ============================================================
// AUDIO PLAY CLIP — the Daisy Seed3 clip player (Phase 2).
//
// Same public API and behavior as the Teensy AudioPlayClip
// (src/custom-objects/play_clip.h on the baseline branch): setClip/play/
// stop/noteOff, normalized start/end/loop points, speed, loop crossfade,
// reverse-when-start-above-end, the attack/release envelopes and the
// UI-facing getters. The DSP itself lives in ClipPlayerCore (ported 1:1);
// this facade adds the concurrency the T41 did with __disable_irq():
//
//   - The parameter block (clip pointer, length, points, speed, ...) is
//     written by the control loop and snapshotted by the audio callback
//     under a seqlock: a torn read of the compound setClip() state is
//     impossible, so the pointer swap can never expose a half-updated
//     clip (the plan's "seqlock/double-buffer instead of __disable_irq").
//   - Commands (play/stop/noteOff/setClip) travel through a small
//     single-producer/single-consumer ring: the control side pushes, the
//     audio side drains at the next block boundary. Commands are ordered
//     events, not state, so they cannot ride the seqlock block (the audio
//     side would have to write it back to clear them).
//
// Single-writer assumption (documented, same class of guarantee as the
// plan's aligned-32-bit float stores): one control-loop writer per field,
// one audio-callback reader/writer per core state. Cortex-M7 aligned
// 32-bit loads/stores are atomic in practice; seq_/head_/tail_ are
// volatile so the compiler cannot cache or split them.
// ============================================================

#include "ClipPlayerCore.h"

#include <stdint.h>
#include <string.h>

namespace nsg {
namespace audio {

// Pure clamp (Settings.h has one too; kept local so this header stays
// independent of the settings module).
template <typename T>
inline T clipConstrain(T value, T low, T high) {
  if (value < low)
    return low;
  if (value > high)
    return high;
  return value;
}

class AudioPlayClip {
public:
  // ---- control side (≈ the Teensy API, verbatim semantics) ----

  // Attach a clip buffer. `lengthSamples` is the clip length in samples
  // (the T41 took 128-sample blocks; the loader reports samples now).
  // Resets the play position and all points to the full clip.
  void setClip(const int16_t *clip, uint32_t lengthSamples) {
    seqLock();
    params_.clip = clip;
    params_.clipLength = lengthSamples;
    params_.startPoint = 0;
    params_.endPoint = lengthSamples;
    params_.loopStartPoint = 0;
    params_.loopEndPoint = lengthSamples;
    params_.crossFadeLength =
        (uint32_t)((float)(params_.loopEndPoint - params_.loopStartPoint) *
                   params_.crossFade);
    seqUnlock();
    pushCommand(CMD_SET_CLIP);
  }

  void play() {
    if (snapshot().clip == nullptr)
      return; // the T41 printed an error and ignored play() without a clip
    pushCommand(CMD_PLAY);
  }

  // Stop playing: fade out over ~2 blocks instead of cutting immediately.
  void stop() { pushCommand(CMD_STOP); }

  // Stop looping and play to the end of the clip.
  void noteOff() { pushCommand(CMD_NOTE_OFF); }

  // Sets the start position. 0 and 1 represent the start and end of a clip.
  void setStartPoint(float position) {
    seqLock();
    params_.startPoint = calClipPosition(position);
    seqUnlock();
  }
  // Sets the stop position. 0 and 1 represent the start and end of a clip.
  void setEndPoint(float position) {
    seqLock();
    params_.endPoint = calClipPosition(position);
    seqUnlock();
  }
  // Sets the loop start position. 0 and 1 represent the start and end of a clip.
  void setLoopStartPoint(float position) {
    seqLock();
    params_.loopStartPoint = calClipPosition(position);
    params_.crossFadeLength = recomputeCrossFadeLength();
    seqUnlock();
  }
  // Sets the loop stop position. 0 and 1 represent the start and end of a clip.
  void setLoopEndPoint(float position) {
    seqLock();
    params_.loopEndPoint = calClipPosition(position);
    params_.crossFadeLength = recomputeCrossFadeLength();
    seqUnlock();
  }
  // Enable or disable looping.
  void loop(bool enable) {
    seqLock();
    params_.isLoop = enable;
    seqUnlock();
  }
  // Sets the playback speed. 1.0 is normal speed, 0.5 is half speed,
  // 2.0 is double speed... etc.
  void setSpeed(float speed) {
    seqLock();
    params_.speed = speed;
    seqUnlock();
  }
  // Sets the ratio of crossfade when looping. 0.0 is no crossfade, 1.0 means
  // the entire loop duration is crossfaded.
  void setLoopCrossFade(float ratio) {
    seqLock();
    params_.crossFade = ratio;
    params_.crossFadeLength = recomputeCrossFadeLength();
    seqUnlock();
  }

  // ---- read-only accessors for UI ----

  // Returns whether the clip is playing (audio-side state).
  bool playing() { return core_.playing(); }
  // Returns the current position in the clip, 0..1 (0 and 1 represent the
  // start and end of a clip).
  float getCurrentPosition() {
    ClipPlayerSnapshot snap = snapshot();
    return (snap.clipLength > 0) ? core_.position() / (float)snap.clipLength
                                 : 0.0f;
  }
  bool isLooping() {
    return snapshot().isLoop;
  }
  uint32_t getClipLength() { return snapshot().clipLength; }
  // Loop region normalized (0..1).
  float getLoopStartNormalized() { return normalized(params_.loopStartPoint); }
  float getLoopEndNormalized() { return normalized(params_.loopEndPoint); }
  float getLoopCrossFade() { return snapshot().crossFade; }
  float getSpeed() { return snapshot().speed; }
  // Sample start/end point accessors (normalized 0..1).
  float getStartPointNormalized() { return normalized(params_.startPoint); }
  float getEndPointNormalized() { return normalized(params_.endPoint); }

  // ---- audio side (audio callback only) ----

  // Render `n` samples of mono float output. Drains pending commands,
  // snapshots the parameter block once and runs the DSP core.
  void Process(float *out, uint32_t n) {
    ClipPlayerSnapshot snap = snapshot();
    ClipCommand cmd;
    while (popCommand(cmd))
      core_.ApplyCommand(cmd, snap);
    core_.Process(snap, out, n);
  }

private:
  struct Params {
    const int16_t *clip = nullptr;
    uint32_t clipLength = 0;
    float speed = 1.0f;
    uint32_t startPoint = 0;
    uint32_t endPoint = 0;
    uint32_t loopStartPoint = 0;
    uint32_t loopEndPoint = 0;
    float crossFade = 0.1f; // default loop crossfade: without it the loop
                            // wrap is a hard step (click)
    uint32_t crossFadeLength = 0;
    bool isLoop = false;
  };

  // ---- seqlock (control writes, audio reads) ----

  void seqLock() { seq_++; }
  void seqUnlock() {
    __asm__ __volatile__("" ::: "memory"); // compiler barrier
    seq_++;
  }

  // Consistent snapshot: retry while a writer holds the lock. The retry is
  // bounded in practice (writers are short, non-blocking critical sections
  // in the control loop); a pathological livelock would stall the callback,
  // which is the same failure mode the T41's __disable_irq had, milder.
  ClipPlayerSnapshot snapshot() {
    for (;;) {
      uint32_t s1 = seq_;
      __asm__ __volatile__("" ::: "memory");
      if (s1 & 1u)
        continue; // writer active
      Params copy;
      memcpy(&copy, &params_, sizeof(copy));
      __asm__ __volatile__("" ::: "memory");
      if (seq_ == s1) {
        ClipPlayerSnapshot snap;
        snap.clip = copy.clip;
        snap.clipLength = copy.clipLength;
        snap.speed = copy.speed;
        snap.startPoint = copy.startPoint;
        snap.endPoint = copy.endPoint;
        snap.loopStartPoint = copy.loopStartPoint;
        snap.loopEndPoint = copy.loopEndPoint;
        snap.crossFade = copy.crossFade;
        snap.crossFadeLength = copy.crossFadeLength;
        snap.isLoop = copy.isLoop;
        return snap;
      }
      // Torn read: retry.
    }
  }

  // ---- SPSC command ring (control pushes, audio pops) ----

  static const uint32_t kCmdRingSize = 16; // power of two

  void pushCommand(ClipCommand cmd) {
    uint32_t head = cmdHead_ + 1;
    if (head - cmdTail_ <= kCmdRingSize) {
      // Ring not full: publish the slot, then the head.
      cmdRing_[cmdHead_ & (kCmdRingSize - 1)] = (uint8_t)cmd;
      __asm__ __volatile__("" ::: "memory");
      cmdHead_ = head;
    }
    // Full: drop (a run of >16 queued player commands means the control
    // loop is wedged; dropping is the least-bad option, same spirit as the
    // T41's fire-and-forget play()/stop()).
  }

  bool popCommand(ClipCommand &cmd) {
    if (cmdTail_ == cmdHead_)
      return false;
    cmd = (ClipCommand)cmdRing_[cmdTail_ & (kCmdRingSize - 1)];
    __asm__ __volatile__("" ::: "memory");
    cmdTail_++;
    return true;
  }

  // ---- helpers ----

  uint32_t calClipPosition(float position) {
    return (uint32_t)((float)params_.clipLength *
                      clipConstrain(position, 0.0f, 1.0f));
  }
  uint32_t recomputeCrossFadeLength() {
    return (uint32_t)((float)(params_.loopEndPoint - params_.loopStartPoint) *
                      params_.crossFade);
  }
  float normalized(uint32_t samplePoint) const {
    uint32_t len = params_.clipLength;
    return (len > 0) ? (float)samplePoint / (float)len : 0.0f;
  }

  Params params_;
  volatile uint32_t seq_ = 0;
  volatile uint32_t cmdHead_ = 0;
  volatile uint32_t cmdTail_ = 0;
  uint8_t cmdRing_[kCmdRingSize] = {};
  ClipPlayerCore core_;
};

} // namespace audio
} // namespace nsg

#endif // NSG_AUDIO_PLAY_CLIP_H