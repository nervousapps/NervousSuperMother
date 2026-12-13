#ifndef GAIN_SMOOTHER_H
#define GAIN_SMOOTHER_H

#include <Audio.h>
#include <math.h>

// ============================================================
// GAIN SMOOTHER
//
// AudioMixer4/AudioAmplifier apply gain() at the next audio block
// with no interpolation, so direct writes from encoders/CV produce
// zipper noise. This helper records a target per (object, channel)
// and ramps the current value toward it from gainSmoothTick()
// (call once per loop()). The first set() snaps immediately so
// boot-time initialization is not faded.
// ============================================================

class GainSmoother {
public:
  // One entry per (object, channel) ever smoothed. The firmware needs 40:
  //   samplemixL/R pan gains (8 players x L/R)   16
  //   per-player volume amps                     8
  //   fxReverb_amplifier L/R                     2
  //   effectInputMix L/R ch0-3 (the FX sends)    8
  //   masterMix L/R ch1-ch2 (i2s2/usb levels)    4
  //   i2s2_fx_preamp L/R (input gain)            2
  // 64 leaves headroom; an overflow is reported instead of dropped silently
  // (the old 32-entry cap discarded the i2s2/USB FX-send gains outright,
  // which made those parameters dead knobs).
  static const uint8_t MAX_ENTRIES = 64;

  struct Entry {
    AudioAmplifier *amp; // set when smoothing an amplifier
    AudioMixer4 *mix;    // set when smoothing a mixer channel
    uint8_t channel;
    float target;
    float current;
    bool used;
  };

  static void setAmp(AudioAmplifier &a, float target) {
    set(&a, nullptr, 0, target);
  }
  static void setMix(AudioMixer4 &m, uint8_t channel, float target) {
    set(nullptr, &m, channel, target);
  }

  // Call once per loop(): move all active gains toward their targets.
  static void tick() {
    const float alpha = 0.2f; // per loop() call; settles in a few ms
    Entry *e = entries();
    for (uint8_t i = 0; i < MAX_ENTRIES; i++) {
      if (!e[i].used || e[i].current == e[i].target)
        continue;
      e[i].current += (e[i].target - e[i].current) * alpha;
      if (fabsf(e[i].target - e[i].current) < 0.001f)
        e[i].current = e[i].target;
      apply(e[i]);
    }
  }

private:
  static Entry *entries() {
    static Entry e[MAX_ENTRIES];
    return e;
  }

  static void set(AudioAmplifier *a, AudioMixer4 *m, uint8_t ch, float target) {
    Entry *e = entries();
    for (uint8_t i = 0; i < MAX_ENTRIES; i++) {
      if (e[i].used && e[i].amp == a && e[i].mix == m && e[i].channel == ch) {
        e[i].target = target;
        return;
      }
    }
    for (uint8_t i = 0; i < MAX_ENTRIES; i++) {
      if (!e[i].used) {
        e[i].amp = a;
        e[i].mix = m;
        e[i].channel = ch;
        e[i].target = target;
        e[i].current = target; // first set snaps immediately
        e[i].used = true;
        apply(e[i]);
        return;
      }
    }
    // Full: never drop silently. A dropped write is indistinguishable from a
    // dead parameter (that is exactly how the i2s2/USB FX sends broke once).
    Serial.println("GainSmoother: entry table full, gain NOT applied");
  }

  static void apply(const Entry &e) {
    if (e.amp)
      e.amp->gain(e.current);
    else if (e.mix)
      e.mix->gain(e.channel, e.current);
  }
};

#endif // GAIN_SMOOTHER_H
