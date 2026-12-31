#ifndef GAIN_SMOOTHER_H
#define GAIN_SMOOTHER_H

// ============================================================
// GAIN SMOOTHER — anti-zipper ramps over plain floats
//
// Daisy port (Phase 1): no Audio.h. The table ramps float gains keyed by
// a caller-defined id (the Phase 2 audio engine owns the id enum): the
// control loop calls set()/tick(), the audio callback reads get().
// Direct writes from encoders/CV produce zipper noise without the ramp,
// which is why every smoothed gain goes through here. The first set()
// snaps immediately so boot-time initialization is not faded, and a full
// table reports instead of dropping silently (a dropped write is
// indistinguishable from a dead parameter — that is exactly how the
// i2s2/USB FX sends broke once on the Teensy build).
// ============================================================

#include <math.h>
#include <stdint.h>

class GainSmoother {
public:
  // One entry per smoothed gain id ever registered. The firmware needs 40:
  //   samplemixL/R pan gains (8 players x L/R)   16
  //   per-player volume amps                      8
  //   fxReverb level L/R                          2
  //   effectInputMix L/R ch0-3 (the FX sends)     8
  //   masterMix L/R ch1-ch2 (i2s2/usb levels)     4
  //   i2s2 input preamp L/R                       2
  // 64 leaves headroom; an overflow is reported by set() instead of dropped
  // silently.
  static const uint8_t MAX_ENTRIES = 64;

  struct Entry {
    uint16_t key;
    float target;
    float current;
    bool used;
  };

  // Set the target for `key`. First time: snaps to the target (boot-time
  // initialization is not faded). Returns false when the table is full —
  // the gain is NOT applied then; the caller must report it.
  static bool set(uint16_t key, float target) {
    Entry *e = entries();
    for (uint8_t i = 0; i < MAX_ENTRIES; i++) {
      if (e[i].used && e[i].key == key) {
        e[i].target = target;
        return true;
      }
    }
    for (uint8_t i = 0; i < MAX_ENTRIES; i++) {
      if (!e[i].used) {
        e[i].key = key;
        e[i].target = target;
        e[i].current = target; // first set snaps immediately
        e[i].used = true;
        return true;
      }
    }
    return false; // full — never drop silently
  }

  // Write current+target directly (restoring a saved state without a ramp).
  static void snap(uint16_t key, float value) {
    Entry *e = entries();
    for (uint8_t i = 0; i < MAX_ENTRIES; i++) {
      if (e[i].used && e[i].key == key) {
        e[i].target = value;
        e[i].current = value;
        return;
      }
    }
    // Not registered yet: set() snaps on first registration.
    set(key, value);
  }

  // Call once per control-loop tick: move all active gains toward their
  // targets.
  static void tick() {
    const float alpha = 0.2f; // per tick; settles in a few ms
    Entry *e = entries();
    for (uint8_t i = 0; i < MAX_ENTRIES; i++) {
      if (!e[i].used || e[i].current == e[i].target)
        continue;
      e[i].current += (e[i].target - e[i].current) * alpha;
      if (fabsf(e[i].target - e[i].current) < 0.001f)
        e[i].current = e[i].target;
    }
  }

  // Current ramped value for `key` (0.0f when never set). Read from the
  // audio callback.
  static float get(uint16_t key) {
    Entry *e = entries();
    for (uint8_t i = 0; i < MAX_ENTRIES; i++) {
      if (e[i].used && e[i].key == key)
        return e[i].current;
    }
    return 0.0f;
  }

  // Number of registered entries (tests/diagnostics).
  static uint8_t count() {
    uint8_t n = 0;
    Entry *e = entries();
    for (uint8_t i = 0; i < MAX_ENTRIES; i++)
      if (e[i].used)
        n++;
    return n;
  }

private:
  static Entry *entries() {
    static Entry e[MAX_ENTRIES];
    return e;
  }
};

#endif // GAIN_SMOOTHER_H