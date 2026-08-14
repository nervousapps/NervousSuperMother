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
AudioAmplifier main_amplifier_PL;
AudioAmplifier main_amplifier_PR;

AudioMixer4 samplemixL;
AudioMixer4 samplemixR;
AudioMixer4 samplemixPTL;
AudioMixer4 samplemixPTR;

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
// SECTION 3: EFFECTS PROCESSOR — STEREO EFFECT CHAIN OBJECTS
// Chain: i2s2 -> bitcrusher -> rectifier -> wavefolder -> waveshaper
//      -> biquad -> envelope -> delay -> chorus -> flange
//      -> freeverb -> reverb -> fade -> masterMix
// ============================================================

// External delay-line buffers (EXTMEM)
#define CHORUS_BUF_LEN 1024
#define FLANGE_BUF_LEN 1024
EXTMEM short chorusDelayLine_L[CHORUS_BUF_LEN];
EXTMEM short chorusDelayLine_R[CHORUS_BUF_LEN];
EXTMEM short flangeDelayLine_L[FLANGE_BUF_LEN];
EXTMEM short flangeDelayLine_R[FLANGE_BUF_LEN];

// Effect objects (stereo pairs: [0]=Left, [1]=Right)
AudioEffectBitcrusher fxBitcrusher[2];
AudioEffectRectifier fxRectifier[2];
AudioEffectWaveFolder fxWaveFolder[2];
AudioEffectWaveshaper fxWaveshaper[2];
AudioFilterBiquad fxBiquad[2];
AudioEffectEnvelope fxEnvelope[2];
AudioEffectDelay fxDelay[2];
AudioAmplifier fxDelayDry[2];   // Delay wet/dry mix network
AudioAmplifier fxDelayWet[2];
AudioMixer4 fxDelayMix[2];
AudioEffectChorus fxChorus[2];
AudioEffectFlange fxFlange[2];
AudioEffectFreeverb fxFreeverb[2];
AudioEffectReverb fxReverb[2];
AudioEffectFade fxFade[2];

// Effect index constants
#define FX_BITCRUSHER  0
#define FX_RECTIFIER   1
#define FX_WAVEFOLDER  2
#define FX_WAVESHAPER  3
#define FX_BIQUAD      4
#define FX_ENVELOPE    5
#define FX_DELAY       6
#define FX_CHORUS      7
#define FX_FLANGER     8
#define FX_FREEVERB    9
#define FX_REVERB     10
#define FX_FADE       11
#define FX_COUNT     12

// Pointer arrays: effect output source for chain traversal
// (Delay uses fxDelayMix as output, all others use the effect itself)
AudioStream *const fxEffect_L[FX_COUNT] = {
  &fxBitcrusher[0],   &fxRectifier[0],   &fxWaveFolder[0],   &fxWaveshaper[0],
  &fxBiquad[0],       &fxEnvelope[0],   &fxDelay[0],         &fxChorus[0],
  &fxFlange[0],       &fxFreeverb[0],   &fxReverb[0],        &fxFade[0]
};
AudioStream *const fxEffect_R[FX_COUNT] = {
  &fxBitcrusher[1],   &fxRectifier[1],   &fxWaveFolder[1],   &fxWaveshaper[1],
  &fxBiquad[1],       &fxEnvelope[1],   &fxDelay[1],         &fxChorus[1],
  &fxFlange[1],       &fxFreeverb[1],   &fxReverb[1],        &fxFade[1]
};

// Output sources: what feeds the next stage (Delay -> fxDelayMix, others -> effect itself)
AudioStream *const fxOutSrc_L[FX_COUNT] = {
  &fxBitcrusher[0],   &fxRectifier[0],   &fxWaveFolder[0],   &fxWaveshaper[0],
  &fxBiquad[0],       &fxEnvelope[0],   &fxDelayMix[0],      &fxChorus[0],
  &fxFlange[0],       &fxFreeverb[0],   &fxReverb[0],        &fxFade[0]
};
AudioStream *const fxOutSrc_R[FX_COUNT] = {
  &fxBitcrusher[1],   &fxRectifier[1],   &fxWaveFolder[1],   &fxWaveshaper[1],
  &fxBiquad[1],       &fxEnvelope[1],   &fxDelayMix[1],      &fxChorus[1],
  &fxFlange[1],       &fxFreeverb[1],   &fxReverb[1],        &fxFade[1]
};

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

AudioConnection amppatchCord8(amplifiers[0], 0, samplemixPTL, 0);
AudioConnection amppatchCord9(amplifiers[0], 0, samplemixPTR, 0);
AudioConnection amppatchCord10(amplifiers[1], 0, samplemixPTL, 1);
AudioConnection amppatchCord11(amplifiers[1], 0, samplemixPTR, 1);
AudioConnection amppatchCord12(amplifiers[2], 0, samplemixPTL, 2);
AudioConnection amppatchCord13(amplifiers[2], 0, samplemixPTR, 2);
AudioConnection amppatchCord14(amplifiers[4], 0, samplemixPTL, 3);
AudioConnection amppatchCord15(amplifiers[4], 0, samplemixPTR, 3);

// ============================================================
// SECTION 5: OUTPUT ROUTING CONNECTIONS
// ============================================================

// Sample player -> main amplifiers -> master mixers (channel 0)
AudioConnection outputpatchCord0(samplemixL, 0, main_amplifier_L, 0);
AudioConnection outputpatchCord1(samplemixR, 0, main_amplifier_R, 0);  // was input 1 (bug: dropped signal)
AudioConnection spToMasterL(main_amplifier_L, 0, masterMixL, 0);
AudioConnection spToMasterR(main_amplifier_R, 0, masterMixR, 0);

// Extra players (slots 3,5,6,7) -> extra mixers -> master mixers (channel 2)
AudioConnection extraAmpPatchCord0(amplifiers[3], samplemixExtraL);
AudioConnection extraAmpPatchCord1(amplifiers[3], samplemixExtraR);
AudioConnection extraAmpPatchCord2(amplifiers[5], samplemixExtraL);
AudioConnection extraAmpPatchCord3(amplifiers[5], samplemixExtraR);
AudioConnection extraAmpPatchCord4(amplifiers[6], samplemixExtraL);
AudioConnection extraAmpPatchCord5(amplifiers[6], samplemixExtraR);
AudioConnection extraAmpPatchCord6(amplifiers[7], samplemixExtraL);
AudioConnection extraAmpPatchCord7(amplifiers[7], samplemixExtraR);
AudioConnection spExtraToMasterL(samplemixExtraL, 0, masterMixL, 2);
AudioConnection spExtraToMasterR(samplemixExtraR, 0, masterMixR, 2);

// Master mixers -> I2S1 output
// AudioConnection masterToOutL(masterMixL, 0, i2s1, 0);
// AudioConnection masterToOutR(masterMixR, 0, i2s1, 1);
AudioConnection masterToOutL(i2s2, 0, i2s1, 0);
AudioConnection masterToOutR(i2s2, 1, i2s1, 1);

// Sample player -> PT8211
AudioConnection outputpatchCord4(samplemixPTL, 0, main_amplifier_PL, 0);
AudioConnection outputpatchCord5(samplemixPTR, 0, main_amplifier_PR, 0);  // was input 1 (bug: dropped signal)
AudioConnection outputpatchCord6(main_amplifier_PL, 0, pt8211_2_1, 0);
AudioConnection outputpatchCord7(main_amplifier_PR, 0, pt8211_2_1, 1);

// SD input recording connections
AudioConnection inputpatchCord0(inputwavs[0], recordclips[0]);
AudioConnection inputpatchCord1(inputwavs[1], recordclips[1]);
AudioConnection inputpatchCord2(inputwavs[2], recordclips[2]);
AudioConnection inputpatchCord3(inputwavs[3], recordclips[3]);

// ============================================================
// SECTION 6: EFFECTS PROCESSOR CONNECTIONS
// All default-constructed (disconnected). EffectsProcessor::rebuildChain()
// connects them dynamically based on enable/disable state — true bypass.
// ============================================================

// Chain input connections: source -> effect (one per effect per channel)
AudioConnection fxConnIn_L[FX_COUNT];
AudioConnection fxConnIn_R[FX_COUNT];

// WaveFolder extra input (index 2 only — feeds input port 1)
AudioConnection fxConnIn1_L;
AudioConnection fxConnIn1_R;

// Delay wet/dry sub-network (5 internal connections per channel)
AudioConnection fxDelDry_L;
AudioConnection fxDelIn_L;
AudioConnection fxDelWet_L;
AudioConnection fxDelDryMix_L;
AudioConnection fxDelWetMix_L;
AudioConnection fxDelDry_R;
AudioConnection fxDelIn_R;
AudioConnection fxDelWet_R;
AudioConnection fxDelDryMix_R;
AudioConnection fxDelWetMix_R;

// Final output: last enabled effect -> masterMix (channel 1)
AudioConnection fxConnFinal_L;
AudioConnection fxConnFinal_R;

#endif
