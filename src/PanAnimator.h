#ifndef PAN_ANIMATOR_H
#define PAN_ANIMATOR_H

// ============================================================
// PAN ANIMATOR — one global auto-pan effect over all 8 players.
//
// Two modes, one speed (Parameters.h: PARAM_PAN_SPEED / PARAM_PAN_MODE,
// wired by default to POT1 and SWITCH1 in ControlMap.h):
//
//   spatial  every player's pan sweeps around its own stored pan
//            (settings.getPlayerPan) on a shared sine with a per-player
//            phase offset (i * PI/4), so a single wave travels across the
//            players instead of all of them wobbling in unison.
//   random   each player re-picks a random pan position at an interval
//            mapped from the speed (4 s .. 150 ms), staggered at start so
//            the players do not all jump together.
//
// Speed 0 (or the animation off) parks every player back on its stored pan,
// so the effect leaves the mixers exactly where the user put them.
//
// The animator writes the pan mixer gains through setPlayerPanGains() only:
// the stored per-player pan (what the Pan page displays and edits) stays
// untouched and acts as the animation's center. A user edit on the Pan page
// is overwritten by the next tick while the animation runs, and the stored
// value returns the moment the speed goes to 0.
// ============================================================

#include <Arduino.h>
#include <math.h>

#include "GainSmoother.h"
#include "Parameters.h"
#include "SamplePlayer.h"
#include "Settings.h"

// Slowest sweep: 20 s per full cycle at the bottom of the speed travel.
#define PAN_SWEEP_MIN_HZ 0.05f
// The top of the speed travel is PARAM_PAN_SPEED_MAX (10.0 Hz).

// Random mode: re-pick interval at the bottom / top of the speed travel
#define PAN_RANDOM_SLOW_MS 4000u
#define PAN_RANDOM_FAST_MS 150u

namespace {

// LFO phase per player (spatial mode), 0..1 cycles, advanced by elapsed time.
float panPhase[NB_PLAYERS] = {0.0f};

// Random mode: next re-pick time per player (millis()).
unsigned long panNextRandomAt[NB_PLAYERS] = {0};

// Last tick time (shared by both modes); 0 = not running.
unsigned long panLastTickMs = 0;

// True once the animation has stopped and the stored pans are restored.
bool panRestored = true;

// Interval between random re-picks, mapped from the normalized speed.
unsigned long panRandomIntervalMs(float speedNorm) {
  float t = 1.0f - speedNorm; // 0..1 -> slow..fast
  return (unsigned long)(PAN_RANDOM_SLOW_MS - t * (PAN_RANDOM_SLOW_MS - PAN_RANDOM_FAST_MS));
}

// Swing around the stored pan without ever touching the rails: the range is
// the smaller of the two distances to 0 / 1.
float panSwing(float center, float sweep) {
  float halfRange = center < (1.0f - center) ? center : (1.0f - center);
  return center + (sweep - 0.5f) * 2.0f * halfRange;
}

} // namespace

// Restore every player's stored pan (the animation's exit state).
void panAnimationRestore() {
  for (byte p = 0; p < NB_PLAYERS; p++)
    setPlayerPanGains(p, settings.getPlayerPan(p));
  panRestored = true;
}

// Advance the animation. Call once per loop(); dt comes from millis() so the
// rate is stable regardless of the loop's frame time.
void updatePanAnimation() {
  float speedNorm = settings.getPanSpeed();
  bool randomMode = settings.getPanMode();

  // Speed 0 = off: park on the stored pans (once), then idle.
  if (speedNorm <= 0.0f) {
    if (!panRestored)
      panAnimationRestore();
    panLastTickMs = 0;
    return;
  }
  panRestored = false;

  unsigned long now = millis();
  if (panLastTickMs == 0 || now < panLastTickMs) {
    // First tick after a (re)start: seed the phases and stagger the random
    // picks, but apply nothing yet — the next tick computes from a sane dt.
    panLastTickMs = now;
    for (byte p = 0; p < NB_PLAYERS; p++)
      panPhase[p] = 0.0f;
    float interval = panRandomIntervalMs(speedNorm);
    for (byte p = 0; p < NB_PLAYERS; p++)
      panNextRandomAt[p] = now + (unsigned long)p * (interval / 8u + 1u);
    return;
  }
  float dt = (float)(now - panLastTickMs) / 1000.0f;
  panLastTickMs = now;

  if (!randomMode) {
    // Spatial: shared sine with a per-player phase offset, around the stored
    // pan. The gains glide through the GainSmoother ramp.
    float rateHz = PAN_SWEEP_MIN_HZ + speedNorm * (PARAM_PAN_SPEED_MAX - PAN_SWEEP_MIN_HZ);
    for (byte p = 0; p < NB_PLAYERS; p++) {
      panPhase[p] += dt * rateHz;
      if (panPhase[p] > 1.0f)
        panPhase[p] -= floorf(panPhase[p]); // keep the float small
      float sweep = 0.5f + 0.5f * sinf(2.0f * PI * panPhase[p] + p * (PI / 4.0f));
      setPlayerPanGains(p, panSwing(settings.getPlayerPan(p), sweep));
    }
    return;
  }

  // Random: each player re-picks on its own schedule.
  unsigned long interval = panRandomIntervalMs(speedNorm);
  for (byte p = 0; p < NB_PLAYERS; p++) {
    if (now >= panNextRandomAt[p]) {
      panNextRandomAt[p] = now + interval;
      // random(n) = 0..n-1; /255 keeps the full 0..1 travel.
      setPlayerPanGains(p, random(256) / 255.0f);
    }
  }
}

#endif // PAN_ANIMATOR_H