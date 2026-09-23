#ifndef SAMPLE_PLAYER_AUDIO_CONNECTIONS_H
#define SAMPLE_PLAYER_AUDIO_CONNECTIONS_H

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

// Charge wav to array block
AudioRecordClip *recordclips = new AudioRecordClip[NB_PLAYERS / 2];
AudioPlaySdWav *inputwavs = new AudioPlaySdWav[NB_PLAYERS / 2];

AudioAmplifier *amplifiers = new AudioAmplifier[NB_PLAYERS];

AudioAmplifier main_amplifier_L;
AudioAmplifier main_amplifier_R;

// Given: after the players mixers, when sample-player audio flows to the
// main amplifiers, then this amplifier applies gain 5.0 (set in initSpAudioObjects).
AudioAmplifier sp_postmix_amp_L;
AudioAmplifier sp_postmix_amp_R;

AudioMixer4 samplemixL;
AudioMixer4 samplemixR;

// Extra mixers for players not routed through samplemixL/R
// (players 3, 5, 6, 7 — slots whose amplifiers aren't in the primary mix)
AudioMixer4 samplemixExtraL;
AudioMixer4 samplemixExtraR;

// ============================================================
// SECTION 2: SAMPLE PLAYER CONNECTIONS
// ============================================================

// playclip1-4 -> amplifiers[0-3]
AudioConnection samplepatchCord0(playclip1, amplifiers[0]);
AudioConnection samplepatchCord1(playclip2, amplifiers[1]);
AudioConnection samplepatchCord2(playclip3, amplifiers[2]);
AudioConnection samplepatchCord3(playclip4, amplifiers[3]);

// playsdwavs[0-3] -> amplifiers[4-7]
AudioConnection samplepatchCord4(playsdwavs[0], amplifiers[4]);
AudioConnection samplepatchCord5(playsdwavs[1], amplifiers[5]);
AudioConnection samplepatchCord6(playsdwavs[2], amplifiers[6]);
AudioConnection samplepatchCord7(playsdwavs[3], amplifiers[7]);

// amplifiers[0-2,4] -> samplemixL/R (primary mix)
AudioConnection amppatchCord0(amplifiers[0], 0, samplemixL, 0);
AudioConnection amppatchCord1(amplifiers[0], 0, samplemixR, 0);
AudioConnection amppatchCord2(amplifiers[1], 0, samplemixL, 1);
AudioConnection amppatchCord3(amplifiers[1], 0, samplemixR, 1);
AudioConnection amppatchCord4(amplifiers[2], 0, samplemixL, 2);
AudioConnection amppatchCord5(amplifiers[2], 0, samplemixR, 2);
AudioConnection amppatchCord6(amplifiers[4], 0, samplemixL, 3);
AudioConnection amppatchCord7(amplifiers[4], 0, samplemixR, 3);

// amplifiers[3,5,6,7] -> samplemixExtraL/R (extra mix)
AudioConnection extraAmpPatchCord0(amplifiers[3], 0, samplemixExtraL, 0);
AudioConnection extraAmpPatchCord1(amplifiers[3], 0, samplemixExtraR, 0);
AudioConnection extraAmpPatchCord2(amplifiers[5], 0, samplemixExtraL, 1);
AudioConnection extraAmpPatchCord3(amplifiers[5], 0, samplemixExtraR, 1);
AudioConnection extraAmpPatchCord4(amplifiers[6], 0, samplemixExtraL, 2);
AudioConnection extraAmpPatchCord5(amplifiers[6], 0, samplemixExtraR, 2);
AudioConnection extraAmpPatchCord6(amplifiers[7], 0, samplemixExtraL, 3);
AudioConnection extraAmpPatchCord7(amplifiers[7], 0, samplemixExtraR, 3);

// Given: sample player mix, when routing to main amplifier, then through post-mix amplifier (gain 5.0).
AudioConnection outputpatchCord0(samplemixL, 0, sp_postmix_amp_L, 0);
AudioConnection outputpatchCord1(samplemixR, 0, sp_postmix_amp_R, 0);
AudioConnection postmixToMainL(sp_postmix_amp_L, 0, main_amplifier_L, 0);
AudioConnection postmixToMainR(sp_postmix_amp_R, 0, main_amplifier_R, 0);

// samplemixExtraL/R -> main_amplifier_L/R (ch1)
AudioConnection spExtraToMasterL(samplemixExtraL, 0, main_amplifier_L, 1);
AudioConnection spExtraToMasterR(samplemixExtraR, 0, main_amplifier_R, 1);

// inputwavs[i] -> recordclips[i] for SD input recording
AudioConnection inputpatchCord0(inputwavs[0], recordclips[0]);
AudioConnection inputpatchCord1(inputwavs[1], recordclips[1]);
AudioConnection inputpatchCord2(inputwavs[2], recordclips[2]);
AudioConnection inputpatchCord3(inputwavs[3], recordclips[3]);

#endif
