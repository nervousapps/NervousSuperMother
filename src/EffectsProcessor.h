#ifndef EFFECTS_PROCESSOR_H
#define EFFECTS_PROCESSOR_H

#include "AudioConnections.h"
#include <Arduino.h>
#include <Audio.h>
#include <NervousSuperMother.h>

// ============================================================
// EFFECTS PROCESSOR — Audio Core
// Input: I2S2 + sample player (via effectInputMix), Output: I2S1 (via master mixers)
// effectInputMix sums i2s2 line input and sample player send -> fxReverb -> fxReverb_amplifier -> effectMix -> masterMix
// ============================================================

// NervousSuperMother singleton (shared with rest of app, but obtained independently)
NervousSuperMother *const fxDevice = NervousSuperMother::getInstance();

// ============================================================
// REVERB CONSTANTS
// ============================================================

#define REVERB_TIME_MIN 0.1f
#define REVERB_TIME_MAX 5.0f
#define REVERB_TIME_DEFAULT 2.5f

#define REVERB_DAMPING_MIN 0.0f
#define REVERB_DAMPING_MAX 1.0f
#define REVERB_DAMPING_DEFAULT 0.5f

#define LEVEL_MIN 0.0f
#define LEVEL_MAX 1.0f
#define LEVEL_DEFAULT 0.5f

// ============================================================
// REVERB PARAMETERS
// ============================================================

float fxReverbTime = 2.5f;
float fxReverbLevel = 0.5f;
float fxReverbDamping = REVERB_DAMPING_DEFAULT;
float playerToFxSend = 0.0f;
float fxInputGain = 1.0f;

// ============================================================
// PARAMETER HANDLING
// ============================================================

void setFxReverbTime(float value) {
  fxReverbTime = value;
  fxReverb.roomsize(value / REVERB_TIME_MAX);
}

void setFxReverbLevel(float value) {
  fxReverbLevel = value;
  fxReverb_amplifier_L.gain(value);
  fxReverb_amplifier_R.gain(value);
}

void setFxReverbDamping(float value) {
  fxReverbDamping = value;
  fxReverb.damping(value);
}

void setPlayerToFxSend(float value) {
  playerToFxSend = constrain(value, 0.0f, 1.0f);
  effectInputMixL.gain(1, playerToFxSend);
  effectInputMixR.gain(1, playerToFxSend);
}

void setFxInputGain(float value) {
  fxInputGain = constrain(value, 0.0f, 5.0f);
  masterMixL.gain(1, fxInputGain);
  masterMixR.gain(1, fxInputGain);
}

// ============================================================
// AUDIO INITIALIZATION
// ============================================================

void initFxAudioObjects() {
  AudioNoInterrupts();

  // Initialize reverb
  fxReverb.roomsize(REVERB_TIME_DEFAULT / REVERB_TIME_MAX);
  fxReverb.damping(REVERB_DAMPING_DEFAULT);

  // Initialize effect mix (receives reverb output on channel 0)
  effectMixL.gain(0, 1.0f);
  effectMixR.gain(0, 1.0f);

  // Initialize effect input mixer (sums line input + sample player send)
  effectInputMixL.gain(0, 1.0f);   // i2s2 line input (always routed)
  effectInputMixL.gain(1, 0.0f);   // sample player send (off by default)
  effectInputMixR.gain(0, 1.0f);
  effectInputMixR.gain(1, 0.0f);

  // Initialize master mixers:
  //   channel 0: sample player passthrough
  //   channel 1: direct i2s2 input (always on — i2s2 is also wired to effects)
  //   channel 3: effectMix / reverb (fixed unity; level controlled by fxReverb_amplifier_L/R)
  masterMixL.gain(0, 1.0f);  // Sample player passthrough
  masterMixL.gain(1, 1.0f);  // Direct i2s2 input passthrough (always to output)
  masterMixL.gain(3, 1.0f);  // Reverb / effectMix level (fixed; amp set below)
  masterMixR.gain(0, 1.0f);  // Sample player passthrough
  masterMixR.gain(1, 1.0f);  // Direct i2s2 input passthrough (always to output)
  masterMixR.gain(3, 1.0f);  // Reverb / effectMix level (fixed; amp set below)

  fxReverb_amplifier_L.gain(LEVEL_DEFAULT);
  fxReverb_amplifier_R.gain(LEVEL_DEFAULT);

  AudioInterrupts();
}

void setupEffectsProcessor() {
  initFxAudioObjects();
}

#endif