#ifndef EFFECTS_PROCESSOR_H
#define EFFECTS_PROCESSOR_H

#include "AudioConnections.h"
#include "GainSmoother.h"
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
#define LEVEL_MAX 1.0f // dry levels clamped to unity: masterMix sums ch0..ch3, >1 clips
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
  GainSmoother::setAmp(fxReverb_amplifier_L, value);
  GainSmoother::setAmp(fxReverb_amplifier_R, value);
}

void applyReverbDamping(float value) {
  settings.setFxReverbDamping(value);
  fxReverb.damping(value);
}

void applySend(float value) {
  settings.setPlayerToFxSend(constrain(value, 0.0f, 1.0f));
  // Player send is tapped pre-volume: ch1 = EXTMEM clips, ch3 = SD players.
  GainSmoother::setMix(effectInputMixL, 1, settings.getPlayerToFxSend());
  GainSmoother::setMix(effectInputMixR, 1, settings.getPlayerToFxSend());
  GainSmoother::setMix(effectInputMixL, 3, settings.getPlayerToFxSend());
  GainSmoother::setMix(effectInputMixR, 3, settings.getPlayerToFxSend());
}

void applyInputGain(float value) {
  // Dry i2s2 level (masterMix ch1) is owned solely by applyI2s2Volume.
  // Input gain lives on the dedicated i2s2_fx_preamp feeding only the FX
  // path, so it can never clobber the dry level (last write wins there).
  settings.setFxInputGain(constrain(value, 0.0f, 5.0f));
  GainSmoother::setAmp(i2s2_fx_preamp_L, settings.getFxInputGain());
  GainSmoother::setAmp(i2s2_fx_preamp_R, settings.getFxInputGain());
}

void applyI2s2Volume(float value) {
  settings.setI2s2Volume(constrain(value, 0.0f, LEVEL_MAX));
  GainSmoother::setMix(masterMixL, 1, settings.getI2s2Volume());
  GainSmoother::setMix(masterMixR, 1, settings.getI2s2Volume());
}

void applyI2s2FxSend(float value) {
  settings.setI2s2FxSend(constrain(value, 0.0f, 1.0f));
  GainSmoother::setMix(effectInputMixL, 0, settings.getI2s2FxSend());
  GainSmoother::setMix(effectInputMixR, 0, settings.getI2s2FxSend());
}

void applyUsbVolume(float value) {
  settings.setUsbVolume(constrain(value, 0.0f, LEVEL_MAX));
  GainSmoother::setMix(masterMixL, 2, settings.getUsbVolume());
  GainSmoother::setMix(masterMixR, 2, settings.getUsbVolume());
}

void applyUsbFxSend(float value) {
  settings.setUsbFxSend(constrain(value, 0.0f, 1.0f));
  GainSmoother::setMix(effectInputMixL, 2, settings.getUsbFxSend());
  GainSmoother::setMix(effectInputMixR, 2, settings.getUsbFxSend());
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
  //   channel 0: i2s2 line input via preamp (FX send)
  //   channel 1: EXTMEM clip send (pre-volume tap)
  //   channel 2: usb input (FX send)
  //   channel 3: SD player send (pre-volume tap)
  effectInputMixL.gain(0, settings.getI2s2FxSend());     // i2s2 FX send
  effectInputMixL.gain(1, settings.getPlayerToFxSend()); // EXTMEM clip send
  effectInputMixL.gain(2, settings.getUsbFxSend());      // usb FX send
  effectInputMixL.gain(3, settings.getPlayerToFxSend()); // SD player send
  effectInputMixR.gain(0, settings.getI2s2FxSend());
  effectInputMixR.gain(1, settings.getPlayerToFxSend());
  effectInputMixR.gain(2, settings.getUsbFxSend());
  effectInputMixR.gain(3, settings.getPlayerToFxSend());

  // i2s2 FX preamp (fxInputGain 0..5) — separate from the dry path
  i2s2_fx_preamp_L.gain(settings.getFxInputGain());
  i2s2_fx_preamp_R.gain(settings.getFxInputGain());

  // Initialize master mixers via apply functions (single source of truth)
  //   channel 0: sample player passthrough (boosted above unity so sample
  //   players are loud enough in the mix; dacVolume still trims overall level)
  //   channel 1: direct i2s2 input (dry) - controlled by applyI2s2Volume
  //   channel 2: usb input (dry) - controlled by applyUsbVolume
  //   channel 3: effectMix / reverb (1.0 = full level)
  masterMixL.gain(0, 1.5f);
  masterMixL.gain(3, 1.0f);
  masterMixR.gain(0, 1.5f);
  masterMixR.gain(3, 1.0f);
  applyI2s2Volume(settings.getI2s2Volume());
  applyUsbVolume(settings.getUsbVolume());

  GainSmoother::setAmp(fxReverb_amplifier_L, settings.getFxReverbLevel());
  GainSmoother::setAmp(fxReverb_amplifier_R, settings.getFxReverbLevel());

  AudioInterrupts();
}

void setupEffectsProcessor() {
  initFxAudioObjects();
}

#endif