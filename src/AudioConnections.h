#ifndef AUDIO_CONNECTIONS_H
#define AUDIO_CONNECTIONS_H

#include <Audio.h>
#include "custom-objects/CustomAudioObjects.h"

// ============================================================
// DOMAIN HEADERS
//
// These headers define the mode-specific audio objects and
// their internal connections:
//   - SamplePlayerAudioConnections.h: sample players, amplifiers,
//     sample mixers, and all sample-player patch cords.
//   - EffectProcessorAudioConnections.h: reverb, effect mixers,
//     and internal effect-chain patch cords.
//
// AudioConnections.h owns only the shared hardware objects and
// the output-routing patch cords that bridge the two domains.
// ============================================================

#include "SamplePlayerAudioConnections.h"
#include "EffectProcessorAudioConnections.h"

// ============================================================
// SECTION 1: SHARED HARDWARE OBJECTS
//
// Defined here because both SamplePlayer mode and Effects mode
// route through these objects. Not duplicated in the domain
// headers.
// ============================================================

AudioControlSGTL5000 sgtl5000_1;
AudioOutputI2S i2s1;            // Main stereo output (I2S1 / codec)
AudioInputI2S i2s2;             // Line input (I2S2)
AudioOutputPT8211_2 pt8211_2_1; // PT8211 DAC output (stereo)

// Master mixers — combine three buses:
//   channel 0: sample player (main_amplifier_L/R)
//   channel 1: effects processor (effectMixL/R)
//   channel 2: USB input (usbIn)
AudioMixer4 masterMixL;
AudioMixer4 masterMixR;
AudioAmplifier input_amplifier_L;
AudioAmplifier input_amplifier_R;

AudioInputUSB usbIn;            // Receive from computer

// ============================================================
// SECTION 2: OUTPUT ROUTING CONNECTIONS
//
// Bridges the domain-specific buses into the shared master
// mixers, then routes the master mixers to the I2S codec.
// ============================================================

// --- Effects output side: effectMix -> masterMix (channel 1) ---
// AudioConnection effectMix_to_masterMix_L(effectMixL, 0, masterMixL, 1);
// AudioConnection effectMix_to_masterMix_R(effectMixR, 0, masterMixR, 1);
AudioConnection effectMix_to_masterMix_L(i2s2, 0, input_amplifier_L, 0);
AudioConnection effectMix_to_masterMix_R(i2s2, 1, input_amplifier_R, 0);
AudioConnection amp_to_masterMix_L(input_amplifier_L, 0, masterMixL, 1);
AudioConnection amp_to_masterMix_R(input_amplifier_R, 0, masterMixR, 1);

// --- Sample player output: main_amplifier -> masterMix (channel 0) ---
AudioConnection spToMasterL(main_amplifier_L, 0, masterMixL, 0);
AudioConnection spToMasterR(main_amplifier_R, 0, masterMixR, 0);

// --- USB input: usbIn -> masterMix (channel 2) ---
// Channel 2 is used instead of channel 1 to avoid summing USB
// with the effects bus on the same mixer channel. USB gain must
// be set explicitly (e.g. masterMixL.gain(2, 1.0f)) since
// AudioMixer4 defaults all channels to 0.
AudioConnection usb_to_masterMix_L(usbIn, 0, masterMixL, 2);
AudioConnection usb_to_masterMix_R(usbIn, 1, masterMixR, 2);

// --- Master mixers -> I2S codec output ---
AudioConnection masterMixL_to_i2s1(masterMixL, 0, i2s1, 0);
AudioConnection masterMixR_to_i2s1(masterMixR, 0, i2s1, 1);

// ============================================================
// NOTE: PT8211 DAC (pt8211_2_1) is reserved for the effects
// processor. Its input connections are established dynamically
// in the effects chain builder, not hard-wired here.
// ============================================================

#endif
