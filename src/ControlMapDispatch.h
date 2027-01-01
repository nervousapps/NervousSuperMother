#ifndef CONTROL_MAP_DISPATCH_H
#define CONTROL_MAP_DISPATCH_H

// ============================================================
// CONTROL MAP DISPATCHERS — hardware events -> mapped parameters.
//
// Ported from the T41 ControlMap.h dispatchers (inline there; the Phase 1
// rewrite made ControlMap.h pure, so the target dispatch lives here). Same
// semantics over the Seed3 14-entry inventory:
//   - pots/sliders: continuous + boolean targets (value 0..1); actions
//     ignored. Sliders follow the page map while a mapping page is open.
//   - CVs: role per settings. CV role = continuous like a pot. Trigger
//     role = the mapped action fires on gate-assert, the complementary
//     action on gate-release (T41 trigger parity: falling edge = play);
//     boolean targets follow the gate state.
//   - encoder switches: boolean targets get the press state, actions fire
//     on press.
// The overlay hook (notifyHardwareParameter) latches the 2 s hardware-
// parameter echo, exactly like the T41 main.cpp; the OLED rendering of it
// lands in Phase 4 — until then the hook state is kept so the port drops
// in without re-derivation.
// ============================================================

#include "ControlMap.h"

#include "AudioEngine.h"
#include "BankManager.h"
#include "UiContext.h"

#include <stdint.h>

// ============================================================
// ACTIONS (play / stop) — the T41 controlActionPlay/Stop
// ============================================================

inline void controlActionPlay(int player) {
  if (player < 0)
    player = (int)appState().playerIndex;
  nsg::audio::AudioEngine &engine = nsg::audio::AudioEngine::instance();
  if (player < 4) {
    engine.playPlayer((uint8_t)player);
  } else if (banks().editableBank[player][0] != '\0') {
    engine.playStreamFile((uint8_t)player, banks().editableBank[player]);
  }
}

inline void controlActionStop(int player) {
  if (player < 0)
    player = (int)appState().playerIndex;
  nsg::audio::AudioEngine &engine = nsg::audio::AudioEngine::instance();
  if (player < 4) {
    engine.stopPlayer((uint8_t)player);
  } else {
    engine.stopStream((uint8_t)(player - 4));
  }
}

// ============================================================
// DISPATCHERS — registered once, read the active map at call time
// ============================================================

// Pots + sliders (the facade hands them over in inventory order: 0-3 pots,
// 4-7 sliders). Actions are ignored on continuous controls.
inline void muxDispatch(uint8_t controlIndex, float normalized) {
  ControlMapEntry e;
  if (controlIndex < CTRL_SLIDE_FIRST) {
    e = activePotEntry(controlIndex);
  } else if (controlIndex < CTRL_CV_FIRST) {
    e = activeSliderEntry(controlIndex - CTRL_SLIDE_FIRST);
  } else {
    return;
  }
  if (e.target == TARGET_NONE || targetIsAction(e.target))
    return;
  applyMenuParameter(e.target, mapPlayerOf(e), normalized);
}

// CV jacks, continuous role: like a pot.
inline void cvDispatch(uint8_t cvIndex, float normalized) {
  ControlMapEntry e = controlMap().controls[CTRL_CV_FIRST + cvIndex];
  if (e.target == TARGET_NONE || targetIsAction(e.target))
    return;
  applyMenuParameter(e.target, mapPlayerOf(e), normalized);
}

// CV jacks, trigger role. `gate` = asserted. The mapped action fires on
// assert, the complementary one on release (T41 trigger parity); boolean
// targets follow the gate state.
inline void cvGateDispatch(uint8_t cvIndex, bool gate) {
  ControlMapEntry e = controlMap().controls[CTRL_CV_FIRST + cvIndex];
  if (e.target == TARGET_NONE)
    return;
  int player = mapPlayerOf(e);
  if (targetIsBoolean(e.target)) {
    applyMenuParameter(e.target, player, gate ? 1.0f : 0.0f);
    return;
  }
  if (!targetIsAction(e.target))
    return;
  if (gate) {
    if (e.target == TARGET_PLAY)
      controlActionPlay(player);
    else
      controlActionStop(player);
  } else {
    if (e.target == TARGET_PLAY)
      controlActionStop(player);
    else
      controlActionPlay(player);
  }
}

// Encoder switches (entries 12-13): boolean targets get the press state,
// actions fire on press (the menu layer registers its own press handlers
// in Phase 4; until then a mapped switch target is dispatched here).
inline void encSwitchDispatch(uint8_t index, bool pressed) {
  ControlMapEntry e = controlMap().controls[CTRL_ENC_SW_FIRST + index];
  if (e.target == TARGET_NONE)
    return;
  int player = mapPlayerOf(e);
  if (targetIsBoolean(e.target)) {
    applyMenuParameter(e.target, player, pressed ? 1.0f : 0.0f);
    return;
  }
  if (targetIsAction(e.target) && pressed) {
    if (e.target == TARGET_PLAY)
      controlActionPlay(player);
    else
      controlActionStop(player);
  }
}

// ============================================================
// LIVE APPLY — write one entry from the customization UI, persist, apply.
// ============================================================

inline void commitControlMapEntry(uint8_t controlIndex, uint8_t target, int8_t player) {
  if (controlIndex >= NB_CONTROLS)
    return;
  controlMap().controls[controlIndex] = {target, player};
  saveControlMap();
}

#endif // CONTROL_MAP_DISPATCH_H
