#ifndef NSG_AUDIO_GAIN_IDS_H
#define NSG_AUDIO_GAIN_IDS_H

// ============================================================
// ENGINE GAIN IDS + MIX CONSTANTS — Phase 2 audio engine.
//
// The GainSmoother table (src/GainSmoother.h) ramps plain floats keyed by
// these ids: the control loop moves parameters (set/snap/tick), the audio
// callback reads them (get). The Teensy graph needed one smoother key per
// physical mixer channel (L/R mixers, per-bus amps); the float callback
// applies each parameter once to both channels, so the id space is smaller
// than the T41's 40.
//
// Mix constants port 1:1 from the Teensy EffectsProcessor.h /
// SamplePlayer.h gain staging (unity-sum master mix, pre-volume FX send
// taps, post-mix make-up). Keep them in sync with the T41 baseline when
// comparing audio.
// ============================================================

#include <stdint.h>

// ---- smoother keys (one per smoothed gain) ----
enum EngineGainId : uint16_t {
  // Per-player pan gains: 0.5*(1-pan) left, 0.5*pan right (players 0-7).
  GAIN_PAN_L0 = 0, // + player index, 8 keys
  GAIN_PAN_R0 = 8, // + player index, 8 keys
  // Per-player volume amps (0..1).
  GAIN_PLAYER_VOL0 = 16, // + player index, 8 keys
  // Reverb wet level (fxReverb_amplifier L+R share one key in the float mix).
  GAIN_REVERB_LEVEL = 24,
  // FX send levels (effectInputMix channel gains).
  GAIN_SEND_PLAYER = 25, // playerToFxSend (clip + SD send taps)
  GAIN_SEND_I2S2 = 26,   // i2s2FxSend
  GAIN_SEND_USB = 27,    // usbFxSend — INERT until the Phase 6 TinyUSB audio
  // i2s2 FX preamp (0..5).
  GAIN_INPUT_GAIN = 28,
  // Dry bus levels (masterMix channel gains, base gain included by the
  // apply function before it reaches the smoother).
  GAIN_LEVEL_I2S2 = 29,
  GAIN_LEVEL_USB = 30, // INERT until Phase 6
  // Master volume (post-mix float taper gain; replaces the SGTL5000
  // dacVolume register the T41 used).
  GAIN_MASTER_VOLUME = 31,
};

// Convenience: the pan/vol keys carry the player index.
inline uint16_t gainPanL(uint8_t player) {
  return (uint16_t)(GAIN_PAN_L0 + player);
}
inline uint16_t gainPanR(uint8_t player) {
  return (uint16_t)(GAIN_PAN_R0 + player);
}
inline uint16_t gainPlayerVol(uint8_t player) {
  return (uint16_t)(GAIN_PLAYER_VOL0 + player);
}

// ---- mix constants (Teensy parity) ----

// Master mix base gains — the FOUR INPUT GAINS SUM TO 1.0 (unity-sum
// mixer). Each bus volume parameter scales its base gain; a bus turned
// above its default can exceed unity (the user's choice, the peak meters
// show it). The player bus carries the biggest share because the
// per-player amps are 0..1. (EffectsProcessor.h on the T41.)
#define MASTER_MIX_PLAYER_GAIN 0.50f
#define MASTER_MIX_I2S2_GAIN 0.20f
#define MASTER_MIX_USB_GAIN 0.15f
#define MASTER_MIX_FX_GAIN 0.15f

// Post-mix sample make-up gain: per-player gain is 0..1 and pan is <= 0.5
// per side; the T41 split the make-up between sp_postmix_amp (7.5) and the
// masterMix player base gain (0.50). The float callback applies the product
// once after summing all 8 players. (SamplePlayer.h SP_POSTMIX_GAIN.)
#define SP_POSTMIX_GAIN 7.5f
#define SP_PLAYER_BUS_GAIN (SP_POSTMIX_GAIN * MASTER_MIX_PLAYER_GAIN)

// FX-send player mixers: four players per mixer, each at 0.25 so the four
// input gains sum to 1.0 (unity-sum). The send taps are PRE-volume (the raw
// player output feeds the reverb, not the per-player volume).
// (EffectProcessorAudioConnections.h spSendClipMix/spSendSdL/R.)
#define SP_SEND_MIX_GAIN 0.25f

// Reverb parameter ranges (EffectsProcessor.h; the parameter table shares
// PARAM_REVERB_TIME_MIN/MAX from Parameters.h).
#define REVERB_TIME_MIN 0.1f
#define REVERB_TIME_MAX 5.0f
#define REVERB_TIME_DEFAULT 2.5f
#define REVERB_DAMPING_MIN 0.0f
#define REVERB_DAMPING_MAX 1.0f
#define REVERB_DAMPING_DEFAULT 0.5f
#define LEVEL_MIN 0.0f
#define LEVEL_MAX 1.0f // dry levels clamped to unity: masterMix sums >1 clips
#define LEVEL_DEFAULT 0.5f
#define INPUT_GAIN_MAX 5.0f

#endif // NSG_AUDIO_GAIN_IDS_H