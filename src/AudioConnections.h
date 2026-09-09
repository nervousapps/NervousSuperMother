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

// Aggregation mixers and final mixer for effects output -> PT8211
// We aggregate up to 12 effect outputs into three 4-input mixers per channel,
// then feed those into a final 4-input mixer together with the passthrough.
AudioMixer4 fxAggA_L;
AudioMixer4 fxAggB_L;
AudioMixer4 fxAggC_L;
AudioMixer4 fxAggA_R;
AudioMixer4 fxAggB_R;
AudioMixer4 fxAggC_R;
AudioMixer4 fxOutMixL;
AudioMixer4 fxOutMixR;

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

// Permanent routing: connect all effect outputs into aggregation mixers,
// provide passthrough into final mixer, and route final mixer to PT8211.

// Connect effect outputs (left channel) into aggregation mixers (A: idx0-3, B:4-7, C:8-11)
AudioConnection fxOutToAgg_L0(fxBitcrusher[0], 0, fxAggA_L, 0);
AudioConnection fxOutToAgg_L1(fxRectifier[0], 0, fxAggA_L, 1);
AudioConnection fxOutToAgg_L2(fxWaveFolder[0], 0, fxAggA_L, 2);
AudioConnection fxOutToAgg_L3(fxWaveshaper[0], 0, fxAggA_L, 3);
AudioConnection fxOutToAgg_L4(fxBiquad[0], 0, fxAggB_L, 0);
AudioConnection fxOutToAgg_L5(fxEnvelope[0], 0, fxAggB_L, 1);
AudioConnection fxOutToAgg_L6(fxDelayMix[0], 0, fxAggB_L, 2);
AudioConnection fxOutToAgg_L7(fxChorus[0], 0, fxAggB_L, 3);
AudioConnection fxOutToAgg_L8(fxFlange[0], 0, fxAggC_L, 0);
AudioConnection fxOutToAgg_L9(fxFreeverb[0], 0, fxAggC_L, 1);
AudioConnection fxOutToAgg_L10(fxReverb[0], 0, fxAggC_L, 2);
AudioConnection fxOutToAgg_L11(fxFade[0], 0, fxAggC_L, 3);

// Connect effect outputs (right channel) into aggregation mixers
AudioConnection fxOutToAgg_R0(fxBitcrusher[1], 0, fxAggA_R, 0);
AudioConnection fxOutToAgg_R1(fxRectifier[1], 0, fxAggA_R, 1);
AudioConnection fxOutToAgg_R2(fxWaveFolder[1], 0, fxAggA_R, 2);
AudioConnection fxOutToAgg_R3(fxWaveshaper[1], 0, fxAggA_R, 3);
AudioConnection fxOutToAgg_R4(fxBiquad[1], 0, fxAggB_R, 0);
AudioConnection fxOutToAgg_R5(fxEnvelope[1], 0, fxAggB_R, 1);
AudioConnection fxOutToAgg_R6(fxDelayMix[1], 0, fxAggB_R, 2);
AudioConnection fxOutToAgg_R7(fxChorus[1], 0, fxAggB_R, 3);
AudioConnection fxOutToAgg_R8(fxFlange[1], 0, fxAggC_R, 0);
AudioConnection fxOutToAgg_R9(fxFreeverb[1], 0, fxAggC_R, 1);
AudioConnection fxOutToAgg_R10(fxReverb[1], 0, fxAggC_R, 2);
AudioConnection fxOutToAgg_R11(fxFade[1], 0, fxAggC_R, 3);

// Connect aggregation mixers into final output mixer inputs (inputs 1..3)
AudioConnection aggAtoOut_L(fxAggA_L, 0, fxOutMixL, 1);
AudioConnection aggBtoOut_L(fxAggB_L, 0, fxOutMixL, 2);
AudioConnection aggCtoOut_L(fxAggC_L, 0, fxOutMixL, 3);
AudioConnection aggAtoOut_R(fxAggA_R, 0, fxOutMixR, 1);
AudioConnection aggBtoOut_R(fxAggB_R, 0, fxOutMixR, 2);
AudioConnection aggCtoOut_R(fxAggC_R, 0, fxOutMixR, 3);

// Passthrough: line input -> final mixer input 0
AudioConnection i2s2_to_fxOutMix_L(i2s2, 0, pt8211_2_1, 0);
AudioConnection i2s2_to_fxOutMix_R(i2s2, 1, pt8211_2_1, 1);

// Final mixer -> PT8211 DAC
// AudioConnection fxOutMixToPt_L(fxOutMixL, 0, pt8211_2_1, 0);
// AudioConnection fxOutMixToPt_R(fxOutMixR, 0, pt8211_2_1, 1);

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

// Preallocated connector arrays: used to (dis)connect sources to effect inputs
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

// Audio card
AudioInputUSB         usbIn;      // Receive from computer
AudioConnection usb_to_i2s_L(usbIn, 0, masterMixL, 1);
AudioConnection usb_to_i2s_R(usbIn, 1, masterMixR, 1);
AudioConnection i2s2_to_masterMixL(i2s2, 0, masterMixL, 2);
AudioConnection i2s2_to_masterMixR(i2s2, 1, masterMixR, 2);

AudioConnection masterMixL_to_i2s1(masterMixL, 0, i2s1, 0);
AudioConnection masterMixR_to_i2s1(masterMixR, 0, i2s1, 1);

#endif
