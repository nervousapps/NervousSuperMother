#ifndef EFFECTS_PROCESSOR_H
#define EFFECTS_PROCESSOR_H

#include "AudioConnections.h"
#include <Arduino.h>
#include <Audio.h>
#include <NervousSuperMother.h>

// ============================================================
// EFFECTS PROCESSOR — Audio Core
// Input: I2S2 + sample player (via effectInputMix), Output: I2S1 (via master mixers)
// effectInputMix sums i2s2 line input and sample player send -> fxReverb -> fxReverb_amplifier ->
// effectMix -> masterMix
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
#define LEVEL_MAX 2.0f
#define LEVEL_DEFAULT 0.5f

#define INPUT_GAIN_MAX 5.0f

// ============================================================
// REVERB PARAMETERS (loaded from Settings)
// ============================================================

// ============================================================
// PARAMETER HANDLING
// ============================================================

void applyReverbTime(float value) {
  settings.setFxReverbTime(value);
  fxReverb.roomsize(value / REVERB_TIME_MAX);
}

void applyReverbLevel(float value) {
  settings.setFxReverbLevel(value);
  fxReverb_amplifier_L.gain(value);
  fxReverb_amplifier_R.gain(value);
}

void applyReverbDamping(float value) {
  settings.setFxReverbDamping(value);
  fxReverb.damping(value);
}

void applySend(float value) {
  settings.setPlayerToFxSend(constrain(value, 0.0f, 1.0f));
  effectInputMixL.gain(1, settings.getPlayerToFxSend());
  effectInputMixR.gain(1, settings.getPlayerToFxSend());
}

void applyInputGain(float value) {
  settings.setFxInputGain(constrain(value, 0.0f, 5.0f));
  masterMixL.gain(1, settings.getFxInputGain());
  masterMixR.gain(1, settings.getFxInputGain());
}

void applyI2s2Volume(float value) {
  settings.setI2s2Volume(constrain(value, 0.0f, LEVEL_MAX));
  masterMixL.gain(1, settings.getI2s2Volume());
  masterMixR.gain(1, settings.getI2s2Volume());
}

void applyI2s2FxSend(float value) {
  settings.setI2s2FxSend(constrain(value, 0.0f, 1.0f));
  effectInputMixL.gain(0, settings.getI2s2FxSend());
  effectInputMixR.gain(0, settings.getI2s2FxSend());
}

void applyUsbVolume(float value) {
  settings.setUsbVolume(constrain(value, 0.0f, LEVEL_MAX));
  masterMixL.gain(2, settings.getUsbVolume());
  masterMixR.gain(2, settings.getUsbVolume());
}

void applyUsbFxSend(float value) {
  settings.setUsbFxSend(constrain(value, 0.0f, 1.0f));
  effectInputMixL.gain(2, settings.getUsbFxSend());
  effectInputMixR.gain(2, settings.getUsbFxSend());
}

// ============================================================
// AUDIO INITIALIZATION
// ============================================================

void initFxAudioObjects() {
  AudioNoInterrupts();

  // Initialize reverb from settings
  fxReverb.roomsize(settings.getFxReverbTime() / REVERB_TIME_MAX);
  fxReverb.damping(settings.getFxReverbDamping());

  // Initialize effect mix (receives reverb output on channel 0)
  effectMixL.gain(0, 1.0f);
  effectMixR.gain(0, 1.0f);

  // Initialize effect input mixer (sums i2s2 + sample player + usb)
  //   channel 0: i2s2 line input (FX send)
  //   channel 1: sample player send
  //   channel 2: usb input (FX send)
  effectInputMixL.gain(0, settings.getI2s2FxSend());     // i2s2 FX send
  effectInputMixL.gain(1, settings.getPlayerToFxSend()); // sample player send
  effectInputMixL.gain(2, settings.getUsbFxSend());      // usb FX send
  effectInputMixR.gain(0, settings.getI2s2FxSend());
  effectInputMixR.gain(1, settings.getPlayerToFxSend());
  effectInputMixR.gain(2, settings.getUsbFxSend());

  // Initialize master mixers:
  //   channel 0: sample player passthrough
  //   channel 1: direct i2s2 input (dry)
  //   channel 2: usb input (dry)
  //   channel 3: effectMix / reverb (fixed unity; level controlled by fxReverb_amplifier_L/R)
  masterMixL.gain(0, 1.0f);                       // Sample player passthrough
  masterMixL.gain(1, settings.getI2s2Volume());   // Direct i2s2 input (dry volume)
  masterMixL.gain(2, settings.getUsbVolume());    // USB input (dry volume)
  masterMixL.gain(3, 1.0f);                       // Reverb / effectMix level (fixed; amp set below)
  masterMixR.gain(0, 1.0f);                       // Sample player passthrough
  masterMixR.gain(1, settings.getI2s2Volume());   // Direct i2s2 input (dry volume)
  masterMixR.gain(2, settings.getUsbVolume());    // USB input (dry volume)
  masterMixR.gain(3, 1.0f);                       // Reverb / effectMix level (fixed; amp set below)

  fxReverb_amplifier_L.gain(settings.getFxReverbLevel());
  fxReverb_amplifier_R.gain(settings.getFxReverbLevel());

  AudioInterrupts();
}

void setupEffectsProcessor() {
  initFxAudioObjects();
}

#endif