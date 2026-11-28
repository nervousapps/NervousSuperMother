#ifndef EFFECTS_MENU_H
#define EFFECTS_MENU_H

#include "EffectsProcessor.h"
#include "Settings.h"
#include "SharedTypes.h"

// ============================================================
// EFFECTS MENU — UI / Display layer
// Sample player sliders (SLIDE1-8, POT1-2) remain active; effects controls (SLIDE9 damping, SLIDE10
// reverb time, POT3 input gain, POT4 player-to-reverb send, POT5 reverb level)
// ============================================================

// ============================================================
// MENU HANDLERS
// ============================================================

static void fxReverbTimeHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  // SLIDE10 (pin 5) controls reverb time: 0-5 seconds
  float reverbTime = value / 127.0f * REVERB_TIME_MAX;
  applyReverbTime(reverbTime);
  char displayValue[6];
  snprintf(displayValue, sizeof(displayValue), "%.1fs", reverbTime);
  notifyHardwareParameter(16, "TIM", displayValue, (long)(reverbTime * 1000.0f));
  settings.save();
}

static void fxReverbLevelHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  // POT5 controls reverb level: 0-1
  float reverbLevel = value / 127.0f * LEVEL_MAX;
  applyReverbLevel(reverbLevel);
  char displayValue[6];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(reverbLevel * 100.0f));
  notifyHardwareParameter(17, "LVL", displayValue, (long)(reverbLevel * 255.0f));
  settings.save();
}

static void fxReverbDampingHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  // SLIDE9 (pin 4) controls reverb damping: 0-1
  float reverbDamping = value / 127.0f * REVERB_DAMPING_MAX;
  applyReverbDamping(reverbDamping);
  char displayValue[6];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(reverbDamping * 100.0f));
  notifyHardwareParameter(18, "DMP", displayValue, (long)(reverbDamping * 255.0f));
  settings.save();
}

static void fxPlayerToReverbSendHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  // POT4 controls how much of the sample player output is sent to the reverb
  float send = value / 127.0f * LEVEL_MAX;
  applySend(send);
  char displayValue[6];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(send * 100.0f));
  notifyHardwareParameter(19, "SND", displayValue, (long)(send * 255.0f));
  settings.save();
}

static void fxI2s2FxSendHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  // POT3 controls I2S2 FX send: 0-1
  float send = value / 127.0f * LEVEL_MAX;
  applyI2s2FxSend(send);
  char displayValue[6];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(send * 100.0f));
  notifyHardwareParameter(22, "I2S", displayValue, (long)(send * 255.0f));
  settings.save();
}

#endif
