#ifndef MASTER_VOLUME_H
#define MASTER_VOLUME_H

// ============================================================
// MASTER VOLUME — pure pot-position -> codec DAC-volume mapping
//
// The panel volume pot is LINEAR, but sgtl5000_1.dacVolume() maps its
// 0..1 argument linearly in dB: the CHIP_DAC_VOL register is 0x3C = 0 dB
// with 0.5017 dB steps, and the library writes 252 - round(192 * n), so
// 50% pot travel is already -48 dB and the pot only becomes useful in the
// last 10% of its travel. This module compensates with a 40 dB audio
// (log) taper so perceived loudness tracks rotation:
//
//   attenuation dB = -MASTER_TAPER_DB * (1 - pot)
//   dac argument   = 1 + attenuation dB / MASTER_DAC_DB_RANGE
//
// Pure float math (no Arduino/Audio includes) so it host-tests: the
// test/test_master_volume suite pins the endpoints, the mute floor,
// monotonicity and the dB spot checks.
//
// Phase 2 (Daisy): the Seed3 has no SGTL5000 dacVolume register, so the
// same taper is also exposed as a plain linear-domain gain
// (masterVolumeLinearGain) that the audio callback applies to the master
// output. Same perceptual curve, float domain.
// ============================================================

#include <math.h>

// Taper depth in dB: attenuation at pot zero (before the mute floor).
#define MASTER_TAPER_DB 40.0f

// The dac volume register spans 0 dB (0x3C) down to -90 dB over 192
// 0.5017 dB steps: -96.33 dB total, but mute kicks in at 0xFC. This is
// the range the taper is mapped into.
#define MASTER_DAC_DB_RANGE 96.3f

// Pot travel below this fraction mutes the codec outright. The otherwise
// finite taper floor (-40 dB) is audible in a silent room, and a real
// audio pot has electrical noise at its bottom end.
#define MASTER_MUTE_BELOW 0.01f

// SGTL5000 CHIP_DAC_VOL register field -> dB attenuation. 0x3C = 0 dB,
// each step is -0.5017 dB. Mirrors the library's register math so tests
// can check the taper against what the codec actually receives.
inline float masterVolumeDacAttenuationDb(float dacArgument) {
  if (dacArgument <= 0.0f)
    return -96.3f; // muted branch
  if (dacArgument >= 1.0f)
    return 0.0f;                                          // 0 dB
  int field = 252 - (int)(dacArgument * 192.0f + 0.499f); // 0xFC - calcVol(n, 0xC0)
  return -(field - 60) * 0.5017f;                         // 0x3C = 0 dB, +1 = -0.5 dB
}

// Pot position (0..1, raw ADC / 1023) -> dacVolume() argument.
inline float masterVolumeDacArgument(float potNormalized) {
  if (potNormalized <= MASTER_MUTE_BELOW)
    return 0.0f; // hard mute at CCW
  if (potNormalized > 1.0f)
    potNormalized = 1.0f;
  float attenuationDb = -MASTER_TAPER_DB * (1.0f - potNormalized);
  float dacArgument = 1.0f + attenuationDb / MASTER_DAC_DB_RANGE;
  if (dacArgument < 0.0f)
    dacArgument = 0.0f;
  else if (dacArgument > 1.0f)
    dacArgument = 1.0f;
  return dacArgument;
}

// ------------------------------------------------------------
// Daisy Seed3 (Phase 2): the same 40 dB audio taper, but as a plain
// linear-domain gain — the Seed3 codec (TAC5242) has no dacVolume-style
// register in libDaisy, so the engine multiplies the master output by
// this gain in the audio callback (GAIN_MASTER_VOLUME, smoothed like
// every other parameter gain).
//
//   gain = 10^(attenuationDb / 20)
//
// Endpoints match the T41 perceptual curve: pot 1.0 -> 1.0 (0 dB),
// pot 0.5 -> ~0.1 (-20 dB), pot <= MASTER_MUTE_BELOW -> 0 (hard mute).
// ------------------------------------------------------------
inline float masterVolumeLinearGain(float potNormalized) {
  if (potNormalized <= MASTER_MUTE_BELOW)
    return 0.0f; // hard mute at CCW
  if (potNormalized > 1.0f)
    potNormalized = 1.0f;
  float attenuationDb = -MASTER_TAPER_DB * (1.0f - potNormalized);
  // 10^(dB/20): -40 dB .. 0 dB maps to ~0.01 .. 1.0.
  float gain = powf(10.0f, attenuationDb / 20.0f);
  if (gain < 0.0f)
    gain = 0.0f;
  else if (gain > 1.0f)
    gain = 1.0f;
  return gain;
}

#endif // MASTER_VOLUME_H