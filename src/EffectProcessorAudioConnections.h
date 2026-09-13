#ifndef EFFECT_PROCESSOR_AUDIO_CONNECTIONS_H
#define EFFECT_PROCESSOR_AUDIO_CONNECTIONS_H

#include <Audio.h>
#include "custom-objects/CustomAudioObjects.h"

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

// Stereo reverb effect pair (hard-wired, always active in Effects mode)
AudioEffectReverb fxReverb[2];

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
// SECTION 3: INTERNAL EFFECT CHAIN CONNECTIONS
// ============================================================

// Hard-wired stereo reverb: fxReverb -> effectMix
// (Input side — i2s2 -> fxReverb — is wired in AudioConnections.h
//  since i2s2 is a hardware object defined there.)
AudioConnection fxReverb_to_effectMix_L(fxReverb[0], 0, effectMixL, 0);
AudioConnection fxReverb_to_effectMix_R(fxReverb[1], 0, effectMixR, 0);

// ============================================================
// NOTE: Output wiring (effectMixL/R -> masterMix -> i2s1/pt8211)
//       is handled in AudioConnections.h, which owns the hardware
//       objects and the master mixers.
// ============================================================

#endif
