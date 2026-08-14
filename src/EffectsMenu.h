#ifndef EFFECTS_MENU_H
#define EFFECTS_MENU_H

#include "EffectsProcessor.h"

// ============================================================
// EFFECTS MENU — UI / Display layer
// Handles the effects menu navigation, parameter editing,
// and display refresh.  All effect *audio* logic stays in
// EffectsProcessor.h; main.cpp handles the SW3 mode switch.
// ============================================================

// ============================================================
// UI STATE — lives in the menu layer
// ============================================================

int fxMode = 0; // 0 = sample player, 1 = effects (set by SW3 in main.cpp)
int fxCurrentEffect = 0; // currently selected effect in menu
int fxParamPage = 0;     // current parameter page (0 or 1)

// ============================================================
// MENU DISPLAY
// ============================================================

static void fxDisplayRefresh() {
  if (fxMode != 1)
    return;

  // Line 1: >EffectName ON/OFF
  char line1[21];
  memset(line1, ' ', 20);
  line1[20] = '\0';

  char en = (fxEnabled[fxCurrentEffect]) ? 'O' : 'F';
  char ff = (fxEnabled[fxCurrentEffect]) ? 'N' : 'F';
  snprintf(line1, 21, ">%-12s %c%c ", fxDefs[fxCurrentEffect].name, en, ff);
  fxDevice->updateLine(1, line1);

  // Line 2: param info
  char line2[21];
  memset(line2, ' ', 20);
  line2[20] = '\0';

  int pageParams = fxDefs[fxCurrentEffect].paramsPerPage;
  int totalParams = pageParams * fxDefs[fxCurrentEffect].paramPages;
  int globalParamIdx = fxParamPage * pageParams;

  if (totalParams == 0) {
    snprintf(line2, 21, " (no parameters)    ");
  } else {
    int visible = 0;
    int pos = 0;
    for (int p = 0; p < pageParams && (globalParamIdx + p) < totalParams; p++) {
      FxParam *param = &fxDefs[fxCurrentEffect].params[globalParamIdx + p];
      float val = fxParamVals[fxCurrentEffect][globalParamIdx + p];
      if (param->isInt) {
        pos += snprintf(line2 + pos, 21 - pos, "%s:%d ", param->name, (int)val);
      } else {
        pos += snprintf(line2 + pos, 21 - pos, "%s:%g ", param->name, val);
      }
      visible++;
    }
    if (visible == 0) {
      snprintf(line2, 21, " (no parameters)    ");
    }
  }
  fxDevice->updateLine(2, line2);
}

// ============================================================
// MENU HANDLERS
// ============================================================

static void fxEncoder0Handler(byte inputIndex, long value) {
  if (fxMode != 1)
    return;

  fxCurrentEffect = value % FX_COUNT;
  if (fxCurrentEffect < 0)
    fxCurrentEffect += FX_COUNT;
  fxParamPage = 0; // reset page when changing effect
  fxDisplayRefresh();
}

static void fxPress0Handler(byte inputIndex) {
  if (fxMode != 1)
    return;
  setFxEnabled(fxCurrentEffect, !fxEnabled[fxCurrentEffect]);
  fxDisplayRefresh();
}

static void fxDoublePress0Handler(byte inputIndex) {
  if (fxMode != 1)
    return;
  resetFxParams(fxCurrentEffect);
  fxDisplayRefresh();
}

static void fxEncoder1Handler(byte inputIndex, long value) {
  if (fxMode != 1)
    return;

  int totalParams = fxDefs[fxCurrentEffect].paramsPerPage * fxDefs[fxCurrentEffect].paramPages;
  if (totalParams == 0)
    return;

  int globalParamIdx = fxParamPage * fxDefs[fxCurrentEffect].paramsPerPage;
  if (globalParamIdx >= totalParams)
    return;

  setFxParam(fxCurrentEffect, globalParamIdx, (float)value);
  fxDisplayRefresh();
}

static void fxPress1Handler(byte inputIndex) {
  if (fxMode != 1)
    return;
  // Cycle parameter page
  int maxPages = fxDefs[fxCurrentEffect].paramPages;
  fxParamPage = (fxParamPage + 1) % maxPages;
  fxDisplayRefresh();
}

static void fxMuxHandler(byte inputIndex, unsigned int value, int diffToPrevious) {
  if (fxMode != 1)
    return;

  int paramIdx = -1;
  switch (inputIndex) {
  case 0:
    paramIdx = 0;
    break; // SLIDE1
  case 1:
    paramIdx = 1;
    break; // SLIDE2
  case 2:
    paramIdx = 2;
    break; // SLIDE3
  default:
    return;
  }

  int pageParams = fxDefs[fxCurrentEffect].paramsPerPage;
  int totalParams = pageParams * fxDefs[fxCurrentEffect].paramPages;
  int globalParamIdx = fxParamPage * pageParams + paramIdx;
  if (globalParamIdx >= totalParams)
    return;

  setFxParam(fxCurrentEffect, globalParamIdx, (float)value);
  fxDisplayRefresh();
}

static void fxSwitchHandler0(byte inputIndex, bool value) {
  // SW1 (index 0): toggle input mode (mono/stereo)
  if (fxMode != 1)
    return;
  setFxInputMode(value);
  fxDisplayRefresh();
}

// UI state for deferred long-press refresh
static elapsedMillis fxLongPressTimer;
static bool fxAwaitLongPressRefresh = false;

static void fxLongPress0Handler(byte inputIndex) {
  // Encoder 1 long press: toggle input mode
  if (fxMode != 1)
    return;
  setFxInputMode(!fxInputStereo);
  char buf[21];
  snprintf(buf, 21, "INPUT:%-6s      ", fxInputStereo ? "STEREO" : "MONO");
  fxDevice->updateLine(1, buf);
  fxLongPressTimer = 0;
  fxAwaitLongPressRefresh = true;
}

static void fxCheckLongPressRefresh() {
  if (fxAwaitLongPressRefresh && fxLongPressTimer >= 500) {
    fxAwaitLongPressRefresh = false;
    fxDisplayRefresh();
  }
}

// ============================================================
// INITIALIZATION
// ============================================================

static void initEffectsHandlers() {
  // Register encoder handlers
  fxDevice->setHandleEncoderChange(0, fxEncoder0Handler);
  fxDevice->setHandleEncoderChange(1, fxEncoder1Handler);

  // Register button handlers
  fxDevice->setHandlePress(0, fxPress0Handler);
  fxDevice->setHandleDoublePress(0, fxDoublePress0Handler);
  fxDevice->setHandleLongPress(0, fxLongPress0Handler);
  fxDevice->setHandlePress(1, fxPress1Handler);

  // Register mux/slider handlers (SLIDE1-3)
  fxDevice->setHandleMuxControlChange(0, fxMuxHandler);
  fxDevice->setHandleMuxControlChange(1, fxMuxHandler);
  fxDevice->setHandleMuxControlChange(2, fxMuxHandler);

  // Register switch handler (SW1 for input mode)
  fxDevice->setHandleSwitchChange(0, fxSwitchHandler0);

  // Set encoder max values
  fxDevice->updateEncodeursMaxValue(0, FX_COUNT - 1);
  fxDevice->updateEncodeursValue(0, fxCurrentEffect);
  fxDevice->updateEncodeursMaxValue(1, 127);
  fxDevice->updateEncodeursValue(1, 0);

  // Custom display refresh
  fxDevice->setCustomDisplayRefresh(fxDisplayRefresh);
}

#endif
