#ifndef EFFECTS_MENU_H
#define EFFECTS_MENU_H

#include "EffectsProcessor.h"

// ============================================================
// EFFECTS MENU — UI / Display layer
// Slider-only reverb UI: SLIDE10 for time, SLIDE9 for level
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

  // Line 2: T:2.5 L:0.5 (time and level)
  char line2[21];
  memset(line2, ' ', 20);
  line2[20] = '\0';
  snprintf(line2, 21, "T:%.1f L:%.1f    ", fxReverbTime, fxReverbLevel);
  fxDevice->updateLine(2, line2);
}

// ============================================================
// MENU HANDLERS
// ============================================================

static void fxReverbTimeHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  // SLIDE10 (pin 5) controls reverb time: 0-5 seconds
  setFxReverbTime(value / 127.0f * REVERB_TIME_MAX);
  fxDisplayRefresh();
}

static void fxReverbLevelHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  // SLIDE9 (pin 4) controls reverb level: 0-1
  setFxReverbLevel(value / 127.0f * LEVEL_MAX);
  fxDisplayRefresh();
}

static void fxDoublePress0Handler(byte inputIndex) {
  // Reset to defaults: time=2.5s, level=0.5
  setFxReverbTime(REVERB_TIME_DEFAULT);
  setFxReverbLevel(LEVEL_DEFAULT);
  fxDisplayRefresh();
}

// ============================================================
// INITIALIZATION
// ============================================================

static void initEffectsHandlers() {
  // Register mux/slider handlers
  fxDevice->setHandleMuxControlChange(SLIDE10, fxReverbTimeHandler);
  fxDevice->setHandleMuxControlChange(SLIDE9, fxReverbLevelHandler);

  // Register double-press handler for reset
  fxDevice->setHandleDoublePress(0, fxDoublePress0Handler);

  // Custom display refresh
  fxDevice->setCustomDisplayRefresh(fxDisplayRefresh);
}

#endif