#ifndef EFFECTS_PROCESSOR_H
#define EFFECTS_PROCESSOR_H

#include "AudioConnections.h"
#include <Arduino.h>
#include <Audio.h>
#include <NervousSuperMother.h>

// ============================================================
// EFFECTS PROCESSOR — Audio Core
// Input: I2S2, Output: I2S1 (via master mixers)
// Hard-wired stereo reverb: i2s2 -> fxReverb -> masterMix
// ============================================================

// NervousSuperMother singleton (shared with rest of app, but obtained independently)
NervousSuperMother *const fxDevice = NervousSuperMother::getInstance();

// ============================================================
// REVERB CONSTANTS
// ============================================================

#define REVERB_TIME_MIN 0.1f
#define REVERB_TIME_MAX 5.0f
#define REVERB_TIME_DEFAULT 2.5f

#define LEVEL_MIN 0.0f
#define LEVEL_MAX 1.0f
#define LEVEL_DEFAULT 0.5f

// ============================================================
// REVERB PARAMETERS
// ============================================================

float fxReverbTime = 2.5f;
float fxReverbLevel = 0.5f;

// ============================================================
// PARAMETER HANDLING
// ============================================================

void setFxReverbTime(float value) {
  fxReverbTime = value;
  for (int chan = 0; chan < 2; chan++) {
    fxReverb[chan].reverbTime(value);
  }
}

void setFxReverbLevel(float value) {
  fxReverbLevel = value;
  masterMixL.gain(1, value);
  masterMixR.gain(1, value);
}

// ============================================================
// AUDIO INITIALIZATION
// ============================================================

void initFxAudioObjects() {
  AudioNoInterrupts();

  // Initialize reverb
  for (int chan = 0; chan < 2; chan++) {
    fxReverb[chan].reverbTime(2.5f);
  }

  // Initialize master mixers — sample player on channel 0, effects on channel 1
  // The reverb connects to channel 1, so this must be enabled
  masterMixL.gain(0, 1.0f);  // Sample player passthrough
  masterMixL.gain(1, 0.5f);  // Reverb level
  masterMixR.gain(0, 1.0f);  // Sample player passthrough
  masterMixR.gain(1, 0.5f);  // Reverb level

  AudioInterrupts();
}

void setupEffectsProcessor() {
  initFxAudioObjects();
}

#endif