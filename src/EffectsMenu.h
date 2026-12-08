#ifndef EFFECTS_MENU_H
#define EFFECTS_MENU_H

#include "ControlMap.h"
#include "EffectsProcessor.h"
#include "Settings.h"
#include "SharedTypes.h"

// ============================================================
// EFFECTS MENU — UI / Display layer
// All hardware controls are routed through the persisted control map
// (ControlMap.h dispatchers). These handlers are thin wrappers over
// applyMenuParameter(), kept as named targets for the map.
// ============================================================

// ============================================================
// MENU HANDLERS
// ============================================================

__attribute__((unused)) static void fxReverbTimeHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  // SLIDE10 (mux ch 5) controls reverb time: 0.1-5 seconds
  (void)inputIndex;
  (void)diffToPrevious;
  applyMenuParameter(16, -1, value / 127.0f);
}

__attribute__((unused)) static void fxReverbLevelHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  // POT5 controls reverb level: 0-2
  (void)inputIndex;
  (void)diffToPrevious;
  applyMenuParameter(17, -1, value / 127.0f);
}

__attribute__((unused)) static void fxReverbDampingHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  // SLIDE9 (mux ch 4) controls reverb damping: 0-1
  (void)inputIndex;
  (void)diffToPrevious;
  applyMenuParameter(18, -1, value / 127.0f);
}

__attribute__((unused)) static void fxPlayerToReverbSendHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  // POT4 controls how much of the sample player output is sent to the reverb
  (void)inputIndex;
  (void)diffToPrevious;
  applyMenuParameter(19, -1, value / 127.0f);
}

__attribute__((unused)) static void fxI2s2FxSendHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  // POT3 controls I2S2 FX send: 0-1
  (void)inputIndex;
  (void)diffToPrevious;
  applyMenuParameter(22, -1, value / 127.0f);
}

__attribute__((unused)) static void fxUsbFxSendHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  // POT2 controls USB FX send: 0-1
  (void)inputIndex;
  (void)diffToPrevious;
  applyMenuParameter(24, -1, value / 127.0f);
}

#endif
