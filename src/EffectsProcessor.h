#ifndef EFFECTS_PROCESSOR_H
#define EFFECTS_PROCESSOR_H

#include "AudioConnections.h"
#include <Arduino.h>
#include <Audio.h>
#include <NervousSuperMother.h>

// ============================================================
// EFFECTS PROCESSOR — Audio Core
// Input: I2S2, Output: I2S1 (via master mixers)
// Handles all effect objects, parameter application, and
// dynamic chain (re)building for true bypass.
// ============================================================

// NervousSuperMother singleton (shared with rest of app, but obtained independently)
NervousSuperMother *const fxDevice = NervousSuperMother::getInstance();

// Final output routing is done via the mixers defined in AudioConnections.h

// ============================================================
// CONSTANTS
// ============================================================

#define WAVESHAPE_LEN 257

// ============================================================
// EFFECT PARAMETER DEFINITIONS
// ============================================================

struct FxParam {
  const char *name;
  float min, max;
  float value; // default (and reset) value
  bool isInt;
};

struct FxDef {
  const char *name;
  int paramPages;    // number of parameter pages (1 or 2)
  int paramsPerPage; // params per page (max 3)
  FxParam params[6]; // up to 3 params per page x 2 pages
};

// Parameter value storage (shared between audio core and menu)
static float fxParamVals[FX_COUNT][6] = {};

static FxDef fxDefs[FX_COUNT] = {
  {// Bitcrusher
   "Bitcrush",
   1,
   2,
   {{"bits", 1, 16, 16, true}, {"sr", 100, 44100, 44100, true}}},
  {// Rectifier
   "Rectify",
   1,
   0,
   {}},
  {// WaveFolder
   "WaveFold",
   1,
   0,
   {}},
  {// Waveshaper
   "WaveShpe",
   1,
   1,
   {{"shape", 0.1, 1.0, 0.5f, false}}},
  {// Biquad Filter
   "Biquad",
   1,
   3,
   {{"freq", 20, 20000, 1000, false}, {"Q", 0.1, 10.0, 0.7, false}, {"type", 0, 5, 0, true}}},
  {// Envelope
   "Envelope",
   2,
   3,
   {{"att", 1, 5000, 10.5f, false},
    {"dec", 1, 5000, 35, false},
    {"sus", 0, 1, 0.5f, false},
    {"rel", 1, 5000, 300, false}}},
  {// Delay
   "Delay",
   1,
   3,
   {{"time", 1, 500, 100, true}, {"fb", 0, 0.95, 0.0f, false}, {"wd", 0, 1, 0.5f, false}}},
  {// Chorus
   "Chorus",
   1,
   1,
   {{"voices", 1, 16, 2, true}}},
  {// Flange
   "Flange",
   1,
   3,
   {{"off", 0, 500, 0, true}, {"dep", 0, 500, 100, true}, {"rate", 0.01, 10, 0.2f, false}}},
  {// Freeverb
   "Freeverb",
   1,
   2,
   {{"size", 0, 1, 0.3f, false}, {"damp", 0, 1, 0.5f, false}}},
  {// Reverb
   "Reverb",
   1,
   1,
   {{"time", 0, 5, 2.5f, false}}},
  {// Fade
   "Fade",
   1,
   1,
   {{"time", 0, 5000, 500, true}}}};

// Waveshaper curve
static float fxWaveshape[WAVESHAPE_LEN];

// ============================================================
// AUDIO STATE — needed by rebuildChain
// ============================================================

bool fxEnabled[FX_COUNT] = {}; // all disabled initially

// ============================================================
// HELPER
// ============================================================

static void biquadSetPeak(AudioFilterBiquad &bq, float freq, float Q, float gainDb) {
  double w0 = freq * (2.0 * M_PI / AUDIO_SAMPLE_RATE_EXACT);
  double alpha = sin(w0) / (2.0 * Q);
  double cosW0 = cos(w0);
  double A = pow(10.0, gainDb / 40.0);
  double scale = 1073741824.0 / (1.0 + alpha / A);
  int coef[5];
  coef[0] = (int)((1.0 + alpha * A) * scale); // b0
  coef[1] = (int)((-2.0 * cosW0) * scale);    // b1
  coef[2] = (int)((1.0 - alpha * A) * scale); // b2
  coef[3] = (int)((-2.0 * cosW0) * scale);    // a1
  coef[4] = (int)((1.0 - alpha / A) * scale); // a2
  bq.setCoefficients(0, coef);
}

// ============================================================
// PARAMETER APPLICATION
// ============================================================

static void applyFxParamPerChannel(int fxIndex, int paramIdx, float value, int chan) {
  switch (fxIndex) {
  case FX_BITCRUSHER:
    if (paramIdx == 0)
      fxBitcrusher[chan].bits((uint8_t)value);
    else if (paramIdx == 1)
      fxBitcrusher[chan].sampleRate(value);
    break;
  case FX_BIQUAD:
    if (paramIdx == 0) {
      int type = (int)fxParamVals[FX_BIQUAD][2];
      if (type == 0)
        fxBiquad[chan].setLowpass(0, value, fxParamVals[FX_BIQUAD][1]);
      else if (type == 1)
        fxBiquad[chan].setHighpass(0, value, fxParamVals[FX_BIQUAD][1]);
      else if (type == 2)
        fxBiquad[chan].setBandpass(0, value, fxParamVals[FX_BIQUAD][1]);
      else if (type == 3)
        fxBiquad[chan].setNotch(0, value, fxParamVals[FX_BIQUAD][1]);
      else if (type == 4)
        biquadSetPeak(fxBiquad[chan], value, fxParamVals[FX_BIQUAD][1], 0.0f);
      else if (type == 5)
        fxBiquad[chan].setLowShelf(0, value, fxParamVals[FX_BIQUAD][1], 0.0f);
    } else if (paramIdx == 1) {
      int type = (int)fxParamVals[FX_BIQUAD][2];
      if (type == 0)
        fxBiquad[chan].setLowpass(0, fxParamVals[FX_BIQUAD][0], value);
      else if (type == 1)
        fxBiquad[chan].setHighpass(0, fxParamVals[FX_BIQUAD][0], value);
      else if (type == 2)
        fxBiquad[chan].setBandpass(0, fxParamVals[FX_BIQUAD][0], value);
      else if (type == 3)
        fxBiquad[chan].setNotch(0, fxParamVals[FX_BIQUAD][0], value);
      else if (type == 4)
        biquadSetPeak(fxBiquad[chan], fxParamVals[FX_BIQUAD][0], value, 0.0f);
      else if (type == 5)
        fxBiquad[chan].setLowShelf(0, fxParamVals[FX_BIQUAD][0], value, 0.0f);
    }
    break;
  case FX_ENVELOPE:
    if (paramIdx == 0)
      fxEnvelope[chan].attack(value);
    else if (paramIdx == 1)
      fxEnvelope[chan].decay(value);
    else if (paramIdx == 2)
      fxEnvelope[chan].sustain(value);
    else if (paramIdx == 3)
      fxEnvelope[chan].release(value);
    break;
  case FX_DELAY:
    if (paramIdx == 0)
      fxDelay[chan].delay(0, value);
    else if (paramIdx == 1) {
      fxDelayWet[chan].gain(value);
    } else if (paramIdx == 2) {
      fxDelayDry[chan].gain(1.0f - value);
      fxDelayWet[chan].gain(value);
    }
    break;
  case FX_CHORUS:
    if (paramIdx == 0)
      fxChorus[chan].voices((int)value);
    break;
  case FX_FLANGER:
    if (paramIdx == 0 || paramIdx == 1 || paramIdx == 2) {
      fxFlange[chan].voices((int)fxParamVals[FX_FLANGER][0], (int)fxParamVals[FX_FLANGER][1],
                            fxParamVals[FX_FLANGER][2]);
    }
    break;
  case FX_FREEVERB:
    if (paramIdx == 0)
      fxFreeverb[chan].roomsize(value);
    else if (paramIdx == 1)
      fxFreeverb[chan].damping(value);
    break;
  case FX_REVERB:
    if (paramIdx == 0)
      fxReverb[chan].reverbTime(value);
    break;
  default:
    break;
  }
}

static void applyFxParams(int fxIndex) {
  if (fxIndex < 0 || fxIndex >= FX_COUNT)
    return;
  int totalParams = fxDefs[fxIndex].paramsPerPage * fxDefs[fxIndex].paramPages;
  for (int p = 0; p < totalParams; p++) {
    applyFxParamPerChannel(fxIndex, p, fxParamVals[fxIndex][p], 0);
    applyFxParamPerChannel(fxIndex, p, fxParamVals[fxIndex][p], 1);
  }
}

// ============================================================
// PARAMETER SCALING + APPLICATION — one interface for the menu layer
// ============================================================

static void setFxParam(int fxIndex, int paramIdx, float rawValue) {
  if (fxIndex < 0 || fxIndex >= FX_COUNT)
    return;
  FxParam *param = &fxDefs[fxIndex].params[paramIdx];
  float scaled = param->min + rawValue / 127.0f * (param->max - param->min);
  if (param->isInt) {
    fxParamVals[fxIndex][paramIdx] = (float)(int)(scaled + 0.5f);
  } else {
    fxParamVals[fxIndex][paramIdx] = scaled;
  }
  if (fxParamVals[fxIndex][paramIdx] < param->min)
    fxParamVals[fxIndex][paramIdx] = param->min;
  if (fxParamVals[fxIndex][paramIdx] > param->max)
    fxParamVals[fxIndex][paramIdx] = param->max;
  applyFxParamPerChannel(fxIndex, paramIdx, fxParamVals[fxIndex][paramIdx], 0);
  applyFxParamPerChannel(fxIndex, paramIdx, fxParamVals[fxIndex][paramIdx], 1);
}

// ============================================================
// CHAIN REBUILD — Dynamic connect/disconnect for true bypass
// ============================================================

void rebuildChain(int chan) {
  AudioNoInterrupts();

  // The effect chain is permanently wired via the `chain_*` connections in
  // AudioConnections.h. We don't connect/disconnect audio patch cords at
  // runtime; instead `rebuildChain()` updates mixer gains to select passthrough
  // or the enabled effect output.

  // Use preallocated connectors to wire the chain per-effect. Disconnect all
  // connectors first, then reconnect only the links needed to implement
  // per-effect bypass (no dynamic new/delete).
  AudioStream *const *fxObj = (chan == 0) ? fxEffect_L : fxEffect_R;
  AudioStream *const *fxOut = (chan == 0) ? fxOutSrc_L : fxOutSrc_R;
  AudioConnection *connIn = (chan == 0) ? fxConnIn_L : fxConnIn_R;
  AudioConnection *connFinal = (chan == 0) ? &fxConnFinal_L : &fxConnFinal_R;

  // Disconnect ALL effect connections for this channel
  for (int i = 0; i < FX_COUNT; i++) {
    connIn[i].disconnect();
  }
  connFinal->disconnect();

  // Disconnect WaveFolder extra input and delay sub-network
  if (chan == 0) {
    fxConnIn1_L.disconnect();
    fxDelDry_L.disconnect();
    fxDelIn_L.disconnect();
    fxDelWet_L.disconnect();
    fxDelDryMix_L.disconnect();
    fxDelWetMix_L.disconnect();
  } else {
    fxConnIn1_R.disconnect();
    fxDelDry_R.disconnect();
    fxDelIn_R.disconnect();
    fxDelWet_R.disconnect();
    fxDelDryMix_R.disconnect();
    fxDelWetMix_R.disconnect();
  }

  // Effects are always stereo: L channel from i2s2 port 0, R channel from i2s2 port 1
  AudioStream *src = &i2s2;

  for (int i = 0; i < FX_COUNT; i++) {
    if (!fxEnabled[i])
      continue;
    

    // Connect source -> effect input using the preallocated connector
    if (i == FX_WAVEFOLDER) {
      // WaveFolder: connect both inputs from same source
      if (chan == 0) {
        fxConnIn1_L.connect(*src, 0, fxWaveFolder[0], 1);
      } else {
        fxConnIn1_R.connect(*src, 0, fxWaveFolder[1], 1);
      }
      connIn[i].connect(*src, 0, *fxObj[i], 0);
    } else if (i == FX_DELAY) {
      // Delay sub-network
      if (chan == 0) {
        fxDelDry_L.connect(*src, 0, fxDelayDry[0], 0);
        fxDelIn_L.connect(*src, 0, fxDelay[0], 0);
        fxDelWet_L.connect(fxDelay[0], 0, fxDelayWet[0], 0);
        fxDelDryMix_L.connect(fxDelayDry[0], 0, fxDelayMix[0], 0);
        fxDelWetMix_L.connect(fxDelayWet[0], 0, fxDelayMix[0], 1);
      } else {
        fxDelDry_R.connect(*src, 0, fxDelayDry[1], 0);
        fxDelIn_R.connect(*src, 0, fxDelay[1], 0);
        fxDelWet_R.connect(fxDelay[1], 0, fxDelayWet[1], 0);
        fxDelDryMix_R.connect(fxDelayDry[1], 0, fxDelayMix[1], 0);
        fxDelWetMix_R.connect(fxDelayWet[1], 0, fxDelayMix[1], 1);
      }
      connIn[i].disconnect(); // Delay input handled by sub-network
    } else {
      connIn[i].connect(*src, 0, *fxObj[i], 0);
    }

    // Update source for next effect
    src = fxOut[i];
  }

  // Final routing: use mixers to select passthrough vs effects output.
  // Determine the last enabled effect index (the chain's final output).
  int lastEnabledIdx = -1;
  for (int i = FX_COUNT - 1; i >= 0; i--) {
    if (fxEnabled[i]) {
      lastEnabledIdx = i;
      break;
    }
  }

  if (lastEnabledIdx < 0) {
    // No effects enabled: passthrough active
    if (chan == 0) {
      fxOutMixL.gain(0, 1.0f);
      fxOutMixL.gain(1, 0.0f);
      fxOutMixL.gain(2, 0.0f);
      fxOutMixL.gain(3, 0.0f);
      for (int g = 0; g < 4; g++) {
        fxAggA_L.gain(g, 0.0f);
        fxAggB_L.gain(g, 0.0f);
        fxAggC_L.gain(g, 0.0f);
      }
    } else {
      fxOutMixR.gain(0, 1.0f);
      fxOutMixR.gain(1, 0.0f);
      fxOutMixR.gain(2, 0.0f);
      fxOutMixR.gain(3, 0.0f);
      for (int g = 0; g < 4; g++) {
        fxAggA_R.gain(g, 0.0f);
        fxAggB_R.gain(g, 0.0f);
        fxAggC_R.gain(g, 0.0f);
      }
    }
  } else {
    // Effects enabled: route final enabled effect into final mixer
    int agg = lastEnabledIdx / 4;
    int inIdx = lastEnabledIdx % 4;
    if (chan == 0) {
      fxOutMixL.gain(0, 0.0f);
      fxOutMixL.gain(1, agg == 0 ? 1.0f : 0.0f);
      fxOutMixL.gain(2, agg == 1 ? 1.0f : 0.0f);
      fxOutMixL.gain(3, agg == 2 ? 1.0f : 0.0f);
      for (int g = 0; g < 4; g++) {
        fxAggA_L.gain(g, (agg == 0 && g == inIdx) ? 1.0f : 0.0f);
        fxAggB_L.gain(g, (agg == 1 && g == inIdx) ? 1.0f : 0.0f);
        fxAggC_L.gain(g, (agg == 2 && g == inIdx) ? 1.0f : 0.0f);
      }
    } else {
      fxOutMixR.gain(0, 0.0f);
      fxOutMixR.gain(1, agg == 0 ? 1.0f : 0.0f);
      fxOutMixR.gain(2, agg == 1 ? 1.0f : 0.0f);
      fxOutMixR.gain(3, agg == 2 ? 1.0f : 0.0f);
      for (int g = 0; g < 4; g++) {
        fxAggA_R.gain(g, (agg == 0 && g == inIdx) ? 1.0f : 0.0f);
        fxAggB_R.gain(g, (agg == 1 && g == inIdx) ? 1.0f : 0.0f);
        fxAggC_R.gain(g, (agg == 2 && g == inIdx) ? 1.0f : 0.0f);
      }
    }
  }

  AudioInterrupts();
}

// ============================================================
// EFFECT ENABLE/DISABLE
// ============================================================

static void setFxEnabled(int fxIndex, bool enabled) {
  if (fxIndex < 0 || fxIndex >= FX_COUNT)
    return;
  if (fxEnabled[fxIndex] == enabled)
    return;

  fxEnabled[fxIndex] = enabled;

  if (enabled) {
    // Apply parameters when enabling
    applyFxParams(fxIndex);

    // Special initialization
    if (fxIndex == FX_CHORUS) {
      for (int chan = 0; chan < 2; chan++) {
        fxChorus[chan].begin((chan == 0) ? chorusDelayLine_L : chorusDelayLine_R, CHORUS_BUF_LEN,
                             (int)fxParamVals[FX_CHORUS][0]);
      }
    } else if (fxIndex == FX_FLANGER) {
      for (int chan = 0; chan < 2; chan++) {
        fxFlange[chan].begin((chan == 0) ? flangeDelayLine_L : flangeDelayLine_R, FLANGE_BUF_LEN,
                             (int)fxParamVals[FX_FLANGER][0], (int)fxParamVals[FX_FLANGER][1],
                             fxParamVals[FX_FLANGER][2]);
      }
    } else if (fxIndex == FX_ENVELOPE) {
      for (int chan = 0; chan < 2; chan++) {
        fxEnvelope[chan].noteOn();
      }
    }
  } else {
    // Reset delay dry/wet when disabling
    if (fxIndex == FX_DELAY) {
      for (int chan = 0; chan < 2; chan++) {
        fxDelayDry[chan].gain(0);
        fxDelayWet[chan].gain(0);
      }
    }
  }

  // Rebuild chain for both channels
  rebuildChain(0);
  rebuildChain(1);
}

static void resetFxParams(int fxIndex) {
  if (fxIndex < 0 || fxIndex >= FX_COUNT)
    return;
  int totalParams = fxDefs[fxIndex].paramsPerPage * fxDefs[fxIndex].paramPages;
  for (int p = 0; p < totalParams; p++) {
    fxParamVals[fxIndex][p] = fxDefs[fxIndex].params[p].value;
  }
  applyFxParams(fxIndex);
}

// ============================================================
// AUDIO INITIALIZATION
// ============================================================

static void initWaveshape() {
  for (int i = 0; i < WAVESHAPE_LEN; i++) {
    float x = (float)i / (WAVESHAPE_LEN - 1) * 2.0f - 1.0f;
    float y = x / (1.0f + fabsf(x)) * 32767.0f;
    fxWaveshape[i] = y;
  }
}

static void initFxParamDefaults() {
  for (int i = 0; i < FX_COUNT; i++) {
    int totalParams = fxDefs[i].paramsPerPage * fxDefs[i].paramPages;
    for (int p = 0; p < 6; p++) {
      fxParamVals[i][p] = (p < totalParams) ? fxDefs[i].params[p].value : 0;
    }
  }
}

static void initFxAudioObjects() {
  AudioNoInterrupts();

  // Initialize Waveshaper
  for (int chan = 0; chan < 2; chan++) {
    fxWaveshaper[chan].shape(fxWaveshape, WAVESHAPE_LEN);
  }

  // Initialize Delay amplifiers
  for (int chan = 0; chan < 2; chan++) {
    fxDelayDry[chan].gain(0.5f);
    fxDelayWet[chan].gain(0.5f);
  }

  // Initialize Biquad
  for (int chan = 0; chan < 2; chan++) {
    fxBiquad[chan].setLowpass(0, 1000, 0.7f);
  }

  // Initialize Envelope
  for (int chan = 0; chan < 2; chan++) {
    fxEnvelope[chan].attack(10.5f);
    fxEnvelope[chan].decay(35.0f);
    fxEnvelope[chan].hold(2.5f);
    fxEnvelope[chan].sustain(0.5f);
    fxEnvelope[chan].release(300.0f);
  }

  // Initialize Freeverb
  for (int chan = 0; chan < 2; chan++) {
    fxFreeverb[chan].roomsize(0.3f);
    fxFreeverb[chan].damping(0.5f);
  }

  // Initialize Reverb
  for (int chan = 0; chan < 2; chan++) {
    fxReverb[chan].reverbTime(2.5f);
  }

  // Initialize master mixers — sample player on channel 0, effects on channel 1
  // The effect chain connects its final output to channel 1, so this must be enabled
  // or the I2S2/reverb path is completely muted even when the chain is valid.
  masterMixL.gain(0, 1.0f);
  masterMixL.gain(1, 1.0f);
  masterMixR.gain(0, 1.0f);
  masterMixR.gain(1, 1.0f);

  // Initialize effect output mixers: default to passthrough (input 0)
  fxOutMixL.gain(0, 1.0f);
  fxOutMixL.gain(1, 0.0f);
  fxOutMixL.gain(2, 0.0f);
  fxOutMixL.gain(3, 0.0f);
  fxOutMixR.gain(0, 1.0f);
  fxOutMixR.gain(1, 0.0f);
  fxOutMixR.gain(2, 0.0f);
  fxOutMixR.gain(3, 0.0f);

  // Ensure aggregation inputs are initially silent
  for (int g = 0; g < 4; g++) {
    fxAggA_L.gain(g, 0.0f);
    fxAggB_L.gain(g, 0.0f);
    fxAggC_L.gain(g, 0.0f);
    fxAggA_R.gain(g, 0.0f);
    fxAggB_R.gain(g, 0.0f);
    fxAggC_R.gain(g, 0.0f);
  }

  AudioInterrupts();
}

void setupEffectsProcessor() {
  initFxParamDefaults();
  initWaveshape();
  initFxAudioObjects();

  // Build initial chain (all effects disabled = direct passthrough)
  rebuildChain(0);
  rebuildChain(1);
}

#endif
