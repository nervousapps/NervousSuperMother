#ifndef AUDIO_CONNECTIONS_H
#define AUDIO_CONNECTIONS_H

#include <Audio.h>
#include "custom-objects/CustomAudioObjects.h"

#define NB_PLAYERS 8 // MUST be /able by 2

// ============================================================
// SECTION 1: SAMPLE PLAYER AUDIO OBJECTS
// ============================================================

AudioPlayClip playclip1;
AudioPlayClip playclip2;
AudioPlayClip playclip3;
AudioPlayClip playclip4;

AudioPlaySdWav *playsdwavs = new AudioPlaySdWav[NB_PLAYERS / 2];
AudioRecordClip *recordclips = new AudioRecordClip[NB_PLAYERS / 2];
AudioPlaySdWav *inputwavs = new AudioPlaySdWav[NB_PLAYERS / 2];

AudioAmplifier *amplifiers = new AudioAmplifier[NB_PLAYERS];

AudioAmplifier main_amplifier_L;
AudioAmplifier main_amplifier_R;

AudioMixer4 samplemixL;
AudioMixer4 samplemixR;

// Extra mixers for players not routed through samplemixL/R
// (players 3, 5, 6, 7 — slots whose amplifiers aren't in the primary mix)
AudioMixer4 samplemixExtraL;
AudioMixer4 samplemixExtraR;

AudioControlSGTL5000 sgtl5000_1;

// ============================================================
// SECTION 2: OUTPUT ROUTING — I2S / CODEC / DAC / MASTER MIX
// ============================================================

AudioOutputI2S i2s1;            // Main stereo output (I2S1)
AudioInputI2S i2s2;             // Line input (I2S2)
AudioOutputPT8211_2 pt8211_2_1; // PT8211 DAC output (stereo)

// Master mixers — combine sample-player output with effects-processor output
AudioMixer4 masterMixL;
AudioMixer4 masterMixR;

// ============================================================
// SECTION 3: HARD-WIRED REVERB
// Chain: i2s2 -> fxReverb -> masterMix
// ============================================================

// Stereo reverb effect pair
AudioEffectReverb fxReverb[2];

// Hard-wired connections: i2s2 -> fxReverb -> masterMix
AudioConnection i2s2_to_fxReverb_L(i2s2, 0, fxReverb[0], 0);
AudioConnection i2s2_to_fxReverb_R(i2s2, 1, fxReverb[1], 0);
AudioConnection fxReverb_to_masterMix_L(fxReverb[0], 0, masterMixL, 1);
AudioConnection fxReverb_to_masterMix_R(fxReverb[1], 0, masterMixR, 1);

// ============================================================
// SECTION 4: SAMPLE PLAYER CONNECTIONS
// ============================================================

AudioConnection samplepatchCord0(playclip1, amplifiers[0]);
AudioConnection samplepatchCord1(playclip2, amplifiers[1]);
AudioConnection samplepatchCord2(playclip3, amplifiers[2]);
AudioConnection samplepatchCord3(playclip4, amplifiers[3]);
AudioConnection samplepatchCord4(playsdwavs[0], amplifiers[4]);
AudioConnection samplepatchCord5(playsdwavs[1], amplifiers[5]);
AudioConnection samplepatchCord6(playsdwavs[2], amplifiers[6]);
AudioConnection samplepatchCord7(playsdwavs[3], amplifiers[7]);

AudioConnection amppatchCord0(amplifiers[0], 0, samplemixL, 0);
AudioConnection amppatchCord1(amplifiers[0], 0, samplemixR, 0);
AudioConnection amppatchCord2(amplifiers[1], 0, samplemixL, 1);
AudioConnection amppatchCord3(amplifiers[1], 0, samplemixR, 1);
AudioConnection amppatchCord4(amplifiers[2], 0, samplemixL, 2);
AudioConnection amppatchCord5(amplifiers[2], 0, samplemixR, 2);
AudioConnection amppatchCord6(amplifiers[4], 0, samplemixL, 3);
AudioConnection amppatchCord7(amplifiers[4], 0, samplemixR, 3);
// Extra players (slots 3,5,6,7) -> extra mixers -> final stereo output
AudioConnection extraAmpPatchCord0(amplifiers[3], 0, samplemixExtraL, 0);
AudioConnection extraAmpPatchCord1(amplifiers[3], 0, samplemixExtraR, 0);
AudioConnection extraAmpPatchCord2(amplifiers[5], 0, samplemixExtraL, 1);
AudioConnection extraAmpPatchCord3(amplifiers[5], 0, samplemixExtraR, 1);
AudioConnection extraAmpPatchCord4(amplifiers[6], 0, samplemixExtraL, 2);
AudioConnection extraAmpPatchCord5(amplifiers[6], 0, samplemixExtraR, 2);
AudioConnection extraAmpPatchCord6(amplifiers[7], 0, samplemixExtraL, 3);
AudioConnection extraAmpPatchCord7(amplifiers[7], 0, samplemixExtraR, 3);


// ============================================================
// SECTION 5: OUTPUT ROUTING CONNECTIONS
// ============================================================

// Primary sample player bus -> final stereo output
AudioConnection outputpatchCord0(samplemixL, 0, main_amplifier_L, 0);
AudioConnection outputpatchCord1(samplemixR, 0, main_amplifier_R, 0);
AudioConnection spExtraToMasterL(samplemixExtraL, 0, main_amplifier_L, 1);
AudioConnection spExtraToMasterR(samplemixExtraR, 0, main_amplifier_R, 1);

// Effect processor output -> PT8211 DAC output
// The final effect chain is connected directly in EffectsProcessor::rebuildChain()
// to pt8211_2_1 instead of routing through masterMix.

// Sample player -> I2S1 output only
AudioConnection outputpatchCord4(main_amplifier_L, 0, masterMixL, 0);
AudioConnection outputpatchCord5(main_amplifier_R, 0, masterMixR, 0);

// PT8211 is reserved for the effects processor only

// SD input recording connections
AudioConnection inputpatchCord0(inputwavs[0], recordclips[0]);
AudioConnection inputpatchCord1(inputwavs[1], recordclips[1]);
AudioConnection inputpatchCord2(inputwavs[2], recordclips[2]);
AudioConnection inputpatchCord3(inputwavs[3], recordclips[3]);

// Audio card
AudioInputUSB         usbIn;      // Receive from computer
AudioConnection usb_to_i2s_L(usbIn, 0, masterMixL, 1);
AudioConnection usb_to_i2s_R(usbIn, 1, masterMixR, 1);

AudioConnection masterMixL_to_i2s1(masterMixL, 0, i2s1, 0);
AudioConnection masterMixR_to_i2s1(masterMixR, 0, i2s1, 1);

#endif
