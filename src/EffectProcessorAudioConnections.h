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
// Sums all inputs and the sample player before the
// reverb, so every source can be sent through the effect chain.
//   channel 0: i2s2 line input via i2s2_fx_preamp (send = i2s2FxSend,
//              preamp gain = fxInputGain 0..5)
//   channel 1: EXTMEM clip send (gain = playerToFxSend, default 0)
//   channel 2: USB input (gain = usbFxSend, default 0)
//   channel 3: SD player send (gain = playerToFxSend, default 0)
AudioMixer4 effectInputMixL;
AudioMixer4 effectInputMixR;

// Dedicated preamp on the i2s2 FX path: owns fxInputGain so it can never
// clobber the dry i2s2 level (masterMix ch1, owned by applyI2s2Volume).
AudioAmplifier i2s2_fx_preamp_L;
AudioAmplifier i2s2_fx_preamp_R;

// i2s2 line input -> preamp -> effect input mixer (channel 0)
AudioConnection i2s2_to_fx_preamp_L(i2s2, 0, i2s2_fx_preamp_L, 0);
AudioConnection i2s2_to_fx_preamp_R(i2s2, 1, i2s2_fx_preamp_R, 0);
AudioConnection fx_preamp_to_effectInputMix_L(i2s2_fx_preamp_L, 0, effectInputMixL, 0);
AudioConnection fx_preamp_to_effectInputMix_R(i2s2_fx_preamp_R, 0, effectInputMixR, 0);

// Pre-volume player send mixers: tap the players BEFORE amplifiers[] so the
// reverb input does not scale with the per-player volume (which used to
// overload the freeverb combs when the post-mix bus was hot).
AudioMixer4 spSendClipMix; // ch0-3: playclip1-4 (mono)
AudioMixer4 spSendSdL;     // ch0-3: playsdwavs[0-3] left
AudioMixer4 spSendSdR;     // ch0-3: playsdwavs[0-3] right

AudioConnection spSendClip0(playclip1, 0, spSendClipMix, 0);
AudioConnection spSendClip1(playclip2, 0, spSendClipMix, 1);
AudioConnection spSendClip2(playclip3, 0, spSendClipMix, 2);
AudioConnection spSendClip3(playclip4, 0, spSendClipMix, 3);
AudioConnection spSendClipToFxL(spSendClipMix, 0, effectInputMixL, 1);
AudioConnection spSendClipToFxR(spSendClipMix, 0, effectInputMixR, 1);

AudioConnection spSendSdL0(playsdwavs[0], 0, spSendSdL, 0);
AudioConnection spSendSdL1(playsdwavs[1], 0, spSendSdL, 1);
AudioConnection spSendSdL2(playsdwavs[2], 0, spSendSdL, 2);
AudioConnection spSendSdL3(playsdwavs[3], 0, spSendSdL, 3);
AudioConnection spSendSdR0(playsdwavs[0], 1, spSendSdR, 0);
AudioConnection spSendSdR1(playsdwavs[1], 1, spSendSdR, 1);
AudioConnection spSendSdR2(playsdwavs[2], 1, spSendSdR, 2);
AudioConnection spSendSdR3(playsdwavs[3], 1, spSendSdR, 3);
AudioConnection spSendSdToFxL(spSendSdL, 0, effectInputMixL, 3);
AudioConnection spSendSdToFxR(spSendSdR, 0, effectInputMixR, 3);

// USB input -> effect input mixer (channel 2)
// Gain is controlled by usbFxSend parameter (0.0-1.0)
AudioConnection usb_to_effectInputMix_L(usbIn, 0, effectInputMixL, 2);
AudioConnection usb_to_effectInputMix_R(usbIn, 1, effectInputMixR, 2);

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
