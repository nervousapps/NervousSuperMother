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

// masterMix base gains — the FOUR INPUT GAINS SUM TO 1.0 (unity-sum mixer:
// four full-scale buses mix to full scale instead of clipping). Each bus
// volume parameter (i2s2/usb/fx level, 0..1) scales its base gain, so a
// bus turned above its default can still exceed unity — that is the user's
// choice, and the peak meters show it. The player bus carries the biggest
// share because the per-player amps are 0..1.
#define MASTER_MIX_PLAYER_GAIN 0.50f
#define MASTER_MIX_I2S2_GAIN 0.20f
#define MASTER_MIX_USB_GAIN 0.15f
#define MASTER_MIX_FX_GAIN 0.15f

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
  GainSmoother::setMix(masterMixL, 1, MASTER_MIX_I2S2_GAIN * settings.getI2s2Volume());
  GainSmoother::setMix(masterMixR, 1, MASTER_MIX_I2S2_GAIN * settings.getI2s2Volume());
}

void applyI2s2FxSend(float value) {
  settings.setI2s2FxSend(constrain(value, 0.0f, 1.0f));
  GainSmoother::setMix(effectInputMixL, 0, settings.getI2s2FxSend());
  GainSmoother::setMix(effectInputMixR, 0, settings.getI2s2FxSend());
}

void applyUsbVolume(float value) {
  settings.setUsbVolume(constrain(value, 0.0f, LEVEL_MAX));
  GainSmoother::setMix(masterMixL, 2, MASTER_MIX_USB_GAIN * settings.getUsbVolume());
  GainSmoother::setMix(masterMixR, 2, MASTER_MIX_USB_GAIN * settings.getUsbVolume());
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

  // Initialize effect mix (receives reverb output on channel 0) — constant, so
  // a direct write (nothing else ever moves it).
  effectMixL.gain(0, 1.0f);
  effectMixR.gain(0, 1.0f);

  // Initialize the effect input mixer (sums i2s2 + sample player + usb):
  //   channel 0: i2s2 line input via preamp (FX send)
  //   channel 1: EXTMEM clip send (pre-volume tap)
  //   channel 2: usb input (FX send)
  //   channel 3: SD player send (pre-volume tap)
  // Every one of those gains goes through its apply function (the single
  // owner of the parameter): the raw .gain() writes that used to live here
  // bypassed GainSmoother, so a dropped smoother write left the audio stuck
  // at the boot value while the page still showed the new one. The apply
  // functions snap on first set, so this restores settings under
  // AudioNoInterrupts() and stays in sync with runtime writes.
  applySend(settings.getPlayerToFxSend());        // player send (ch1 + ch3)
  applyI2s2FxSend(settings.getI2s2FxSend());      // ch0
  applyUsbFxSend(settings.getUsbFxSend());        // ch2
  applyInputGain(settings.getFxInputGain());      // i2s2 FX preamp (0..5)

  // FX-send player mixers: four players per mixer, each at 0.25 so the four
  // input gains sum to 1.0 (unity-sum mixer — four simultaneous full-scale
  // players send 1.0 into the reverb, not 4.0). The per-player send level
  // still comes from effectInputMix ch1/ch3 (playerToFxSend).
  for (uint8_t ch = 0; ch < 4; ch++) {
    spSendClipMix.gain(ch, 0.25f);
    spSendSdL.gain(ch, 0.25f);
    spSendSdR.gain(ch, 0.25f);
  }

  // Initialize master mixers via apply functions (single source of truth).
  // Base gains sum to 1.0 across the four inputs (unity-sum mixer):
  //   channel 0: sample player bus (0.50) — PLAYER_GAIN
  //   channel 1: direct i2s2 input (0.20 x level) - applyI2s2Volume
  //   channel 2: usb input (0.15 x level) - applyUsbVolume
  //   channel 3: effectMix / reverb (0.15) - FX_GAIN
  masterMixL.gain(0, MASTER_MIX_PLAYER_GAIN);
  masterMixL.gain(3, MASTER_MIX_FX_GAIN);
  masterMixR.gain(0, MASTER_MIX_PLAYER_GAIN);
  masterMixR.gain(3, MASTER_MIX_FX_GAIN);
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