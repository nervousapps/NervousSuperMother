#ifndef EFFECTS_MENU_H
#define EFFECTS_MENU_H

#include "EffectsProcessor.h"
#include "Settings.h"

// ============================================================
// EFFECTS MENU — UI / Display layer
// Sample player sliders (SLIDE1-8, POT1-2) remain active; effects controls (SLIDE9 damping, SLIDE10 reverb time, POT3 input gain, POT4 player-to-reverb send, POT5 reverb level)
// ============================================================

// ============================================================
// UI STATE
// ============================================================

enum class Mode { SAMPLE_PLAYER, EFFECTS };

Mode fxMode = Mode::SAMPLE_PLAYER; // SAMPLE_PLAYER = sample player, EFFECTS = effects (set by SW3 in main.cpp)

// ============================================================
// MENU DISPLAY
// ============================================================

static void fxDisplayRefresh() {
  // Line 1: >REVERB ON (hard-wired, always on)
  char line1[21];
  memset(line1, ' ', 20);
  line1[20] = '\0';
  snprintf(line1, 21, ">REVERB ON   ");
  fxDevice->updateLine(1, line1);

  // Line 2: D0.5 T2.5 L0.5 S0.0 (damping, time, level, send)
  char line2[21];
  memset(line2, ' ', 20);
  line2[20] = '\0';
  snprintf(line2, 21, "D%.1f T%.1f L%.1f S%.1f", fxReverbDamping, fxReverbTime, fxReverbLevel, playerToFxSend);
  fxDevice->updateLine(2, line2);
}

// ============================================================
// MENU HANDLERS
// ============================================================

static void fxReverbTimeHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  // SLIDE10 (pin 5) controls reverb time: 0-5 seconds
  setFxReverbTime(value / 127.0f * REVERB_TIME_MAX);
  fxDisplayRefresh();
  settings.getData().fxReverbTime = static_cast<uint16_t>(fxReverbTime * 1000.0f);
  settings.save();
}

static void fxReverbLevelHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  // POT5 controls reverb level: 0-1
  setFxReverbLevel(value / 127.0f * LEVEL_MAX);
  fxDisplayRefresh();
  settings.getData().fxReverbLevel = static_cast<uint8_t>(fxReverbLevel * 255.0f);
  settings.save();
}

static void fxReverbDampingHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  // SLIDE9 (pin 4) controls reverb damping: 0-1
  setFxReverbDamping(value / 127.0f * REVERB_DAMPING_MAX);
  fxDisplayRefresh();
  settings.getData().fxReverbDamping = static_cast<uint8_t>(fxReverbDamping * 255.0f);
  settings.save();
}

static void fxInputGainHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  setFxInputGain(value / 32.0f);
  fxDisplayRefresh();
  settings.getData().fxInputGain = static_cast<uint8_t>(fxInputGain / 5.0f * 255.0f);
  settings.save();
}

static void fxPlayerToReverbSendHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  // POT4 controls how much of the sample player output is sent to the reverb
  setPlayerToFxSend(value / 127.0f * LEVEL_MAX);
  fxDisplayRefresh();
  settings.getData().playerToFxSend = static_cast<uint8_t>(playerToFxSend * 255.0f);
  settings.save();
}

static void fxDoublePress0Handler(byte inputIndex) {
  // Reset to defaults: time=2.5s, level=0.5, damping=0.5, send=0
  setFxReverbTime(REVERB_TIME_DEFAULT);
  setFxReverbLevel(LEVEL_DEFAULT);
  setFxReverbDamping(REVERB_DAMPING_DEFAULT);
  setPlayerToFxSend(0.0f);
  fxDisplayRefresh();
}

// ============================================================
// INITIALIZATION
// ============================================================

static void initEffectsHandlers() {
  // Register sample player slider/pot handlers (remain active in effects mode)
  fxDevice->setHandleMuxControlChange(SLIDE1, setStart1);
  fxDevice->setHandleMuxControlChange(SLIDE2, setEnd1);
  fxDevice->setHandleMuxControlChange(SLIDE3, setSpeed1);
  fxDevice->setHandleMuxControlChange(SLIDE4, setLoopStartPoint1);
  fxDevice->setHandleMuxControlChange(SLIDE5, setStart2);
  fxDevice->setHandleMuxControlChange(SLIDE6, setEnd2);
  fxDevice->setHandleMuxControlChange(SLIDE7, setSpeed2);
  fxDevice->setHandleMuxControlChange(SLIDE8, setLoopStartPoint2);
  fxDevice->setHandleMuxControlChange(POT1, setPan1);
  fxDevice->setHandleMuxControlChange(POT2, setPan2);

  fxDevice->setHandleMuxControlChange(SLIDE10, fxReverbTimeHandler);
  fxDevice->setHandleMuxControlChange(SLIDE9, fxReverbDampingHandler);
  fxDevice->setHandleMuxControlChange(POT5, fxReverbLevelHandler);
  fxDevice->setHandleMuxControlChange(POT4, fxPlayerToReverbSendHandler);

  // Register double-press handler for reset
  fxDevice->setHandleDoublePress(0, fxDoublePress0Handler);

  // Custom display refresh
  fxDevice->setCustomDisplayRefresh(fxDisplayRefresh);
}

#endif