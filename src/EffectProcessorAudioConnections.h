#ifndef EFFECT_PROCESSOR_AUDIO_CONNECTIONS_H
#define EFFECT_PROCESSOR_AUDIO_CONNECTIONS_H

#include "custom-objects/CustomAudioObjects.h"
#include <Audio.h>

// ============================================================
// EFFECT PROCESSOR AUDIO OBJECTS & INTERNAL CHAIN
//
// This header defines the effect-processor audio objects and their
// internal connections only. It does NOT define hardware objects
// (i2s1, i2s2, pt8211, masterMix, sgtl5000, usbIn) — those live in
// AudioConnections.h.
//
// The effect chain ends at effectMixL / effectMixR (the "effect output
// bus"). AudioConnections.h is responsible for wiring effectMixL/R to
// masterMix and the hardware outputs (i2s1, pt8211_2_1, etc.).
// ============================================================

// ============================================================
// SECTION 1: EFFECT OBJECTS
// ============================================================

// Stereo reverb effect (custom Freeverb)
AudioEffectFreeverbStereoFloat fxReverb;

// Pre-effectMix amp for reverb wet-signal level control (see setFxReverbLevel)
AudioAmplifier fxReverb_amplifier_L;
AudioAmplifier fxReverb_amplifier_R;

// --- Future effect placeholders ---
// AudioFilterBiquad fxFilter[2];   // stereo biquad filter pair
// AudioEffectDelay fxDelay[2];     // stereo delay pair
// AudioEffectChorus fxChorus[2];   // stereo chorus pair

// ============================================================
// SECTION 2: EFFECT OUTPUT BUS
// ============================================================

// Effect output bus — the final mix point for the effect chain.
// AudioConnections.h wires effectMixL/R to masterMix and hardware outputs.
AudioMixer4 effectMixL;
AudioMixer4 effectMixR;

// ============================================================
// SECTION 3: EFFECT INPUT MIXER
// ============================================================
// Sums line input (i2s2) and sample player output before the
// reverb, allowing players to be sent through the effect chain.
//   channel 0: i2s2 line input (always routed)
//   channel 1: sample player send (gain 0 by default; controlled
//              via setPlayerToFxSend() — active in Effects mode)
AudioMixer4 effectInputMixL;
AudioMixer4 effectInputMixR;

// i2s2 line input -> effect input mixer (channel 0)
// Gain is controlled by i2s2FxSend parameter (0.0-1.0)
AudioConnection i2s2_to_effectInputMix_L(i2s2, 0, effectInputMixL, 0);
AudioConnection i2s2_to_effectInputMix_R(i2s2, 1, effectInputMixR, 0);

// Sample player output -> effect input mixer (channel 1)
AudioConnection spToEffectInput_L(main_amplifier_L, 0, effectInputMixL, 1);
AudioConnection spToEffectInput_R(main_amplifier_R, 0, effectInputMixR, 1);

// effect input mixer -> fxReverb
AudioConnection effectInput_to_fxReverb_L(effectInputMixL, 0, fxReverb, 0);
AudioConnection effectInput_to_fxReverb_R(effectInputMixR, 0, fxReverb, 1);

// ============================================================
// SECTION 4: INTERNAL EFFECT CHAIN CONNECTIONS
// ============================================================

// Hard-wired stereo reverb: fxReverb -> amplifier -> effectMix
AudioConnection fxReverb_to_amp_L(fxReverb, 0, fxReverb_amplifier_L, 0);
AudioConnection fxReverb_to_amp_R(fxReverb, 1, fxReverb_amplifier_R, 0);
AudioConnection fxReverb_amp_to_effectMix_L(fxReverb_amplifier_L, 0, effectMixL, 0);
AudioConnection fxReverb_amp_to_effectMix_R(fxReverb_amplifier_R, 0, effectMixR, 0);

// ============================================================
// NOTE: Output wiring (effectMixL/R -> masterMix -> i2s1/pt8211)
//       is handled in AudioConnections.h, which owns the hardware
//       objects and the master mixers.
// ============================================================

#endif
