#ifndef EFFECTS_MENU_H
#define EFFECTS_MENU_H

#include "EffectsProcessor.h"
#include "Settings.h"

// ============================================================
// EFFECTS MENU — UI / Display layer
// Sample player sliders (SLIDE1-8, POT1-2) remain active; effects controls (SLIDE9 damping, SLIDE10 reverb time, POT3 input gain, POT4 player-to-reverb send, POT5 reverb level)
// ============================================================

// ============================================================
// MENU HANDLERS
// ============================================================

static void fxReverbTimeHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  // SLIDE10 (pin 5) controls reverb time: 0-5 seconds
  setFxReverbTime(value / 127.0f * REVERB_TIME_MAX);
  settings.getData().fxReverbTime = static_cast<uint16_t>(fxReverbTime * 1000.0f);
  settings.save();
}

static void fxReverbLevelHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  // POT5 controls reverb level: 0-1
  setFxReverbLevel(value / 127.0f * LEVEL_MAX);
  settings.getData().fxReverbLevel = static_cast<uint8_t>(fxReverbLevel * 255.0f);
  settings.save();
}

static void fxReverbDampingHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  // SLIDE9 (pin 4) controls reverb damping: 0-1
  setFxReverbDamping(value / 127.0f * REVERB_DAMPING_MAX);
  settings.getData().fxReverbDamping = static_cast<uint8_t>(fxReverbDamping * 255.0f);
  settings.save();
}

static void fxPlayerToReverbSendHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  // POT4 controls how much of the sample player output is sent to the reverb
  setPlayerToFxSend(value / 127.0f * LEVEL_MAX);
  settings.getData().playerToFxSend = static_cast<uint8_t>(playerToFxSend * 255.0f);
  settings.save();
}

static void fxInputGainHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  // POT3 controls input gain: 0-5V
  setFxInputGain(value / 127.0f * 5.0f);
  settings.getData().fxInputGain = static_cast<uint8_t>(fxInputGain / 5.0f * 255.0f);
  settings.save();
}

#endif
