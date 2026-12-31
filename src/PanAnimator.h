#ifndef PAN_ANIMATOR_H
#define PAN_ANIMATOR_H

// ============================================================
// PAN ANIMATOR — one global auto-pan effect over all 8 players.
//
// Daisy port (Phase 1): pure state + math only — no Arduino, no settings,
// no audio objects. The Phase 2 engine wrapper (updatePanAnimation) reads
// the speed/mode from settings each tick, calls PanAnimator::update() and
// writes the resulting pans through the pan-gain smoother.
//
// Two modes, one speed (Parameters.h: PARAM_PAN_SPEED / PARAM_PAN_MODE,
// wired by default to POT1 and an encoder switch in ControlMap):
//
//   spatial  every player's pan sweeps around its own stored pan
//            (the animation's center) on a shared sine with a per-player
//            phase offset (i * PI/4), so a single wave travels across the
//            players instead of all of them wobbling in unison.
//   random   each player re-picks a random pan position at an interval
//            mapped from the speed (4 s .. 150 ms), staggered at start so
//            the players do not all jump together.
//
// Speed 0 (or the animation off) parks every player back on its stored pan,
// so the effect leaves the mix exactly where the user put them. The stored
// per-player pan (what the Pan page displays and edits) stays untouched and
// acts as the animation's center; a user edit on the Pan page is overwritten
// by the next tick while the animation runs, and the stored value returns
// the moment the speed goes to 0.
// ============================================================

#include <math.h>
#include <stdint.h>

#include "Parameters.h" // PARAM_PAN_SPEED_MAX (pure)
#include "SharedTypes.h" // NB_PLAYERS (pure)

// Slowest sweep: 20 s per full cycle at the bottom of the speed travel.
#define PAN_SWEEP_MIN_HZ 0.05f
// The top of the speed travel is PARAM_PAN_SPEED_MAX (10.0 Hz).

// Random mode: re-pick interval at the bottom / top of the speed travel
#define PAN_RANDOM_SLOW_MS 4000u
#define PAN_RANDOM_FAST_MS 150u

namespace pan_detail {
constexpr float kPi = 3.14159265358979f;
}

// Interval between random re-picks, mapped from the normalized speed:
// 0 -> slow (4 s), 1 -> fast (150 ms).
// NOTE: the Teensy original computed this with `t = 1 - speedNorm`, which
// inverted the mapping (higher speed = slower re-picks). Fixed here; the
// host test pins the corrected direction.
inline uint32_t panRandomIntervalMs(float speedNorm) {
  return (uint32_t)(PAN_RANDOM_SLOW_MS
                    - speedNorm * (PAN_RANDOM_SLOW_MS - PAN_RANDOM_FAST_MS));
}

// Swing around the stored pan without ever touching the rails: the range is
// the smaller of the two distances to 0 / 1.
inline float panSwing(float center, float sweep) {
  float halfRange = center < (1.0f - center) ? center : (1.0f - center);
  return center + (sweep - 0.5f) * 2.0f * halfRange;
}

class PanAnimator {
public:
  // Advance the animation once per control-loop tick.
  //   nowMs      millis(); unsigned wrap is treated as a (re)start, as on
  //              the Teensy build (49-day period, harmless)
  //   speedNorm  0..1 normalized sweep speed (0 = off)
  //   randomMode false = spatial phase sweep, true = random re-picks
  //   storedPans per-player stored pan (the animation's center), 0..1
  //   pans       in/out: the current output pans. On the first tick after a
  //              (re)start they are seeded to the stored pans; in random
  //              mode players that did not re-pick keep their value.
  //   randFn     0..255 random source for random mode (injectable for tests)
  // Returns true when the output changed this tick (false = idle/parked).
  bool update(uint32_t nowMs, float speedNorm, bool randomMode,
              const float storedPans[NB_PLAYERS], float pans[NB_PLAYERS],
              uint8_t (*randFn)()) {
    // Speed 0 = off: park on the stored pans (once), then idle.
    if (speedNorm <= 0.0f) {
      bool changed = false;
      if (!restored_) {
        for (int p = 0; p < NB_PLAYERS; p++)
          pans[p] = storedPans[p];
        restored_ = true;
        changed = true;
      }
      running_ = false;
      lastTickMs_ = 0;
      return changed;
    }
    restored_ = false;

    if (!running_ || nowMs < lastTickMs_) {
      // First tick after a (re)start: seed the phases and stagger the random
      // picks; the output starts at the stored pans (the parked state).
      running_ = true;
      lastTickMs_ = nowMs;
      uint32_t interval = panRandomIntervalMs(speedNorm);
      for (int p = 0; p < NB_PLAYERS; p++) {
        phase_[p] = 0.0f;
        pans[p] = storedPans[p];
        nextRandomAt_[p] =
            nowMs + (uint32_t)p * (interval / 8u + 1u);
      }
      return true;
    }
    float dt = (float)(nowMs - lastTickMs_) / 1000.0f;
    lastTickMs_ = nowMs;

    if (!randomMode) {
      // Spatial: shared sine with a per-player phase offset, around the
      // stored pan. The gains glide through the caller's smoother.
      float rateHz =
          PAN_SWEEP_MIN_HZ
          + speedNorm * (PARAM_PAN_SPEED_MAX - PAN_SWEEP_MIN_HZ);
      for (int p = 0; p < NB_PLAYERS; p++) {
        phase_[p] += dt * rateHz;
        if (phase_[p] > 1.0f)
          phase_[p] -= floorf(phase_[p]); // keep the float small
        float sweep = 0.5f + 0.5f
                      * sinf(2.0f * pan_detail::kPi * phase_[p]
                             + p * (pan_detail::kPi / 4.0f));
        pans[p] = panSwing(storedPans[p], sweep);
      }
      return true;
    }

    // Random: each player re-picks on its own schedule.
    bool changed = false;
    uint32_t interval = panRandomIntervalMs(speedNorm);
    for (int p = 0; p < NB_PLAYERS; p++) {
      if (nowMs >= nextRandomAt_[p]) {
        nextRandomAt_[p] = nowMs + interval;
        // randFn() = 0..255; /255 keeps the full 0..1 travel.
        pans[p] = randFn() / 255.0f;
        changed = true;
      }
    }
    return changed;
  }

  // True once the animation has stopped and the stored pans are restored.
  bool restored() const { return restored_; }

private:
  // LFO phase per player (spatial mode), 0..1 cycles, advanced by elapsed
  // time.
  float phase_[NB_PLAYERS] = {0.0f};

  // Random mode: next re-pick time per player (millis()).
  uint32_t nextRandomAt_[NB_PLAYERS] = {0};

  // Last tick time (shared by both modes).
  uint32_t lastTickMs_ = 0;

  // False while the animation is parked (speed 0).
  bool running_ = false;

  bool restored_ = true;
};

#endif // PAN_ANIMATOR_H