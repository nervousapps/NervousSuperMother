#ifndef CONTROL_MAP_H
#define CONTROL_MAP_H

// ============================================================
// CONTROL MAP — persisted hardware-control -> parameter mapping
//
// Daisy Seed3 inventory (14 entries, plan §3):
//   0..3   = POT1-4        (CD4052B YCOM -> ADC5/PC1)
//   4..7   = SLIDE1-4      (CD4052B XCOM -> ADC4/PA6)
//   8..11  = CV1-4         (ADC0-3; role per settings cvMode — continuous
//                           CV or trigger edges, plan §3)
//   12..13 = ENC1_SW, ENC2_SW (the encoder switches take over the SW1-3
//                           boolean/action roles)
// The T41 trigger jacks are gone (CVs in trigger role cover them) and VOL
// stays dedicated to master volume (not map-able).
//
// The map is persisted in its own QSPI sector (ADR-0004, version 4 — the
// T41 persisted map cannot carry over: different hardware) and is applied
// live on every event. While a menu page with a slider map is open,
// SLIDE1-4 follow the page map; everything else follows the user map.
//
// This header is PURE (host-tested): inventory, labels, validity rules,
// defaults and active-entry resolution. Persistence lives in
// ControlMap.cpp (target); the dispatchers land with the Phase 3 hardware
// layer (they need the audio engine's play/stop hooks).
// ============================================================

#include <stdint.h>
#include <stdio.h>

#include "AppState.h"
#include "Parameters.h"
#include "Settings.h" // CV_ROLE_* (pure)
#include "UiContext.h"

#define CONTROL_MAP_MAGIC 0x4E4D // "NM"
// v4: Daisy Seed3 inventory (14 entries) with fresh factory defaults.
#define CONTROL_MAP_VERSION 4

#define NB_CONTROLS 14
#define NB_POTS 4
#define NB_SLIDERS 4
#define NB_CVS 4
#define NB_ENC_SWITCHES 2

// Inventory layout
#define CTRL_POT_FIRST 0
#define CTRL_SLIDE_FIRST 4
#define CTRL_CV_FIRST 8
#define CTRL_ENC_SW_FIRST 12

// Target ids: 0 = none, 1 = action play, 2 = action stop/clear,
// 4-13 = player-scoped params, 16-24 = global params (menu ids, do not renumber)
#define TARGET_NONE 0
#define TARGET_PLAY 1
#define TARGET_STOP 2

struct ControlMapEntry {
  uint8_t target; // menu function id / action id, 0 = none
  int8_t player;  // 0-7, -1 = n/a (global targets)
};

struct ControlMap {
  uint16_t magic;
  uint8_t version;
  ControlMapEntry controls[NB_CONTROLS];
};

inline ControlMap &controlMap() {
  static ControlMap map;
  return map;
}

// ============================================================
// TARGET HELPERS (the parameter table owns the flags)
// ============================================================

inline bool targetIsAction(uint8_t t) {
  return t == TARGET_PLAY || t == TARGET_STOP;
}
inline bool targetIsBoolean(uint8_t t) {
  const ParamDef *def = paramDef((ParamId)t);
  return def && (def->flags & PARAM_BOOLEAN);
}
inline bool targetIsPlayerScoped(uint8_t t) {
  const ParamDef *def = paramDef((ParamId)t);
  return def && (def->flags & PARAM_MAP_PLAYER);
}

// 3-char labels for display (owned by the parameter table)
inline const char *paramLabel3(uint8_t target) {
  const ParamDef *def = paramDef((ParamId)target);
  return def ? def->label3 : "---";
}

// Full parameter names for the mapping list (owned by the parameter table)
inline const char *paramName(uint8_t target) {
  const ParamDef *def = paramDef((ParamId)target);
  return def ? def->name : "---";
}

// Short control name: P1-4, S1-4, CV1-4, E1-2 (buf >= 4 bytes)
inline void controlLabel(uint8_t controlIndex, char *buf) {
  if (controlIndex < CTRL_SLIDE_FIRST) {
    buf[0] = 'P';
    buf[1] = (char)('1' + controlIndex - CTRL_POT_FIRST);
    buf[2] = '\0';
    return;
  }
  if (controlIndex < CTRL_CV_FIRST) {
    buf[0] = 'S';
    buf[1] = (char)('1' + controlIndex - CTRL_SLIDE_FIRST);
    buf[2] = '\0';
    return;
  }
  if (controlIndex < CTRL_ENC_SW_FIRST) {
    buf[0] = 'C';
    buf[1] = 'V';
    buf[2] = (char)('1' + controlIndex - CTRL_CV_FIRST);
    buf[3] = '\0';
    return;
  }
  buf[0] = 'E';
  buf[1] = (char)('1' + controlIndex - CTRL_ENC_SW_FIRST);
  buf[2] = '\0';
}

// Display order of the controls in the customization list: inventory order
// (P1-4, S1-4, CV1-4, E1-2).
static const uint8_t CONTROL_ORDER[NB_CONTROLS] = {
    0,  1,  2,  3,  4,  5,  6,  7,
    8,  9,  10, 11, 12, 13};

// Selectable targets in the customization menu = the parameter table, in
// row order (none, actions, player params, global params). See kParams.
#define CONTROL_TARGET_COUNT PARAM_COUNT

// Which targets can actually be mapped to a control (dispatchers ignore the
// rest): pots/sliders = continuous + boolean params (no actions);
// CVs = everything (the role suggestion below steers the editor);
// encoder switches = none + actions + boolean params.
inline bool targetValidForControl(uint8_t controlIndex, uint8_t target) {
  if (controlIndex < CTRL_CV_FIRST)
    return !targetIsAction(target);
  if (controlIndex < CTRL_ENC_SW_FIRST)
    return true; // CVs take any target
  return target == TARGET_NONE || targetIsAction(target)
         || targetIsBoolean(target);
}

// Plan §3: when the control-map editor picks a target for a CV jack, the
// suggested role follows the target kind — play/stop/boolean suggest the
// trigger role, continuous targets suggest CV. The explicit setting wins.
inline uint8_t cvRoleSuggestionForTarget(uint8_t target) {
  if (target == TARGET_NONE)
    return CV_ROLE_CV;
  if (targetIsAction(target) || targetIsBoolean(target))
    return CV_ROLE_TRIGGER;
  return CV_ROLE_CV;
}

// ============================================================
// DEFAULTS (fresh store) — plan-locked + active-parameter choices
// ============================================================

inline void defaultsControlMap(ControlMap &m) {
  m.magic = CONTROL_MAP_MAGIC;
  m.version = CONTROL_MAP_VERSION;
  for (int i = 0; i < NB_CONTROLS; i++)
    m.controls[i] = {TARGET_NONE, -1};

  // POT1 = auto-pan speed (locked by the plan: POT1/SW1 factory pair).
  m.controls[0] = {PARAM_PAN_SPEED, -1};
  // POT2-4 = the active FX/bus levels. The T41 POT5 (reverb level) moves
  // here; the T41 POT2 (USB FX send) waits for the Phase 6 USB bus instead
  // of being a dead knob.
  m.controls[1] = {PARAM_I2S2_FX_SEND, -1};
  m.controls[2] = {PARAM_FX_SEND, -1};
  m.controls[3] = {PARAM_REVERB_LEVEL, -1};
  // SLIDE1-4 -> P1: STA, END, SPD, VOL (T41 parity).
  m.controls[4] = {11, 0};
  m.controls[5] = {12, 0};
  m.controls[6] = {PARAM_SPEED, 0};
  m.controls[7] = {PARAM_VOLUME, 0};
  // CV1-4 -> speed P1-P4 (T41 parity; continuous role by default).
  m.controls[8] = {PARAM_SPEED, 0};
  m.controls[9] = {PARAM_SPEED, 1};
  m.controls[10] = {PARAM_SPEED, 2};
  m.controls[11] = {PARAM_SPEED, 3};
  // ENC1_SW takes over SW1's factory role (auto-pan mode); ENC2_SW starts
  // unmapped. (Phase 4 settles how the encoder-switch UI-contract roles —
  // lock/back/home — coexist with mapped targets.)
  m.controls[12] = {PARAM_PAN_MODE, -1};
}

// ============================================================
// PERSISTENCE (target-only; implemented in ControlMap.cpp)
// ============================================================

namespace daisy {
class QSPIHandle;
}

/** Bind the QSPI backend (call once at boot, before loadControlMap()). */
void controlMapInitBackend(daisy::QSPIHandle &qspi);

/** Load the persisted map; invalid/missing blobs get the factory defaults. */
void loadControlMap();

/** Persist the current map. */
void saveControlMap();

// ============================================================
// PAGE SLIDER MAPS — a mapping page overrides the sliders while open
// ============================================================

// Effective page slider map, generated from the descriptors in
// src/ParametersFormat.cpp. The page descriptors are 10-wide (the frozen
// parameter table); the Seed3 panel has 4 sliders — entries 0..3 apply.
inline const ControlMapEntry *pageSliderMapFor(uint8_t functionId) {
  static ControlMapEntry entries[10];
  ParamTarget targets[10];
  if (!paramPageSliderMap(functionId, targets))
    return nullptr;
  for (uint8_t i = 0; i < 10; i++)
    entries[i] = {targets[i].target, targets[i].player};
  return entries;
}

// Effective entry for slider s: page map while a mapping page is open,
// otherwise the user map. The open page id comes from the UI context
// (stored at menu transitions), not from polling the menu framework.
inline ControlMapEntry activeSliderEntry(uint8_t sliderIdx) {
  if (sliderIdx >= NB_SLIDERS)
    return {TARGET_NONE, -1};
  if (ui().inMenu() && ui().activePageId() != 0) {
    const ControlMapEntry *pm = pageSliderMapFor(ui().activePageId());
    if (pm)
      return pm[sliderIdx];
  }
  return controlMap().controls[CTRL_SLIDE_FIRST + sliderIdx];
}

// Effective entry for pot p (page maps never override pots).
inline ControlMapEntry activePotEntry(uint8_t potIdx) {
  if (potIdx >= NB_POTS)
    return {TARGET_NONE, -1};
  return controlMap().controls[CTRL_POT_FIRST + potIdx];
}

// ============================================================
// PARAMETER APPLICATION — one entry point over the parameter table
// ============================================================

inline int mapPlayerOf(ControlMapEntry e) {
  return (e.player >= 0) ? e.player : (int)appState().playerIndex;
}

// Apply a parameter target. normalized = 0..1. All scaling, owner access,
// formatting and persistence live in the parameter table
// (src/Parameters.h); this wrapper only resolves the selected player.
inline void applyMenuParameter(uint8_t functionId, int player,
                               float normalized) {
  if (player < 0)
    player = (int)appState().playerIndex;
  paramApply((ParamId)functionId, (uint8_t)player, normalized);
}

#endif // CONTROL_MAP_H