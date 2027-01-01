#ifndef NSG_UI_MENU_TREE_H
#define NSG_UI_MENU_TREE_H

// ============================================================
// MENU TREE — the screen structure, pure data (Phase 4).
//
// The LCDMenuLib2 tree is gone (plan §4): the frozen LCDML id scheme dies
// with it — persistence uses ParamIds, not menu ids. These ids are fresh and
// internal. The menu STRUCTURE stays identical to the T41's:
//
//   ROOT: Patch, Players, Effects, Inputs, Control Map, MIDI Channel,
//         Save Settings, Samples   (the T41 display order)
//   Patch: Load, Save
//   Players: Overview + the 10 parameter pages (Overview first — the T41
//            position order), each page following the ENC1-selected player
//   Effects: Reverb (Time/Level/Damping), Send, I2S2 FX Send,
//            USB FX Send, Overview, Auto Pan (Speed/Mode)
//   Inputs: Input Gain, I2S2 Volume, USB Volume, CV Mode (new, plan §3),
//           Overview
//   Control Map: Overview + the 14 Seed3 controls (P1-4, S1-4, CV1-4, E1-2)
//
// Parameter pages keep the T41 convention: their screen id IS the ParamId
// (4-13 player pages, 16-24 globals, 147/148 auto-pan) — the frozen
// parameter numbering is the page numbering. Structural screens start at
// 150, past the frozen parameter range, so the two id spaces never collide.
//
// Row labels are NOT here: lists render their labels target-side (bank names
// come from SD, parameter names from the table). The tree owns only
// structure: kinds, row counts, row -> child mapping, and the player-role
// flag (ENC1 picks the player on the Players list and in Samples).
// ============================================================

#include <stdint.h>

namespace nsg {
namespace ui {

enum ScreenKind : uint8_t {
  SCREEN_KIND_LIST = 0,      // scrollable list of rows
  SCREEN_KIND_PARAM_PAGE = 1, // parameter page (id == ParamId)
  SCREEN_KIND_ACTION = 2,    // function screen (target-owned behavior)
};

enum ScreenFlag : uint8_t {
  SCREEN_FLAG_PLAYER_ROLE = 1 << 0, // ENC1 selects the player (0-7) here
};

// Structural screen ids (>= 150; parameter pages use ParamIds directly).
enum StructuralScreenId : uint8_t {
  SCREEN_ROOT = 150,
  SCREEN_PATCH = 151,
  SCREEN_PATCH_LOAD = 152,
  SCREEN_PATCH_SAVE = 153,
  SCREEN_PLAYERS = 154,
  SCREEN_EFFECTS = 155,
  SCREEN_REVERB = 156,
  SCREEN_AUTOPAN = 157,
  SCREEN_INPUTS = 158,
  SCREEN_CV_MODE = 159,
  SCREEN_CONTROL_MAP = 160,
  SCREEN_MAP_OVERVIEW = 161,
  SCREEN_MAP_EDIT_BASE = 162, // + controlIndex (0..13), see CONTROL_ORDER
  SCREEN_MIDI_CHANNEL = 176,
  SCREEN_SAVE_SETTINGS = 177,
  SCREEN_SAMPLES = 178,
};

struct MenuScreenDef {
  uint8_t id;
  ScreenKind kind;
  uint8_t flags;
  uint8_t rowCount; // lists only
  uint8_t paramId;  // param pages only (a ParamId)
};

// The screen table (defined in MenuTree.cpp).
extern const MenuScreenDef kMenuScreens[];
extern const uint8_t kMenuScreenCount;

// nullptr for unknown ids.
const MenuScreenDef *menuScreenDef(uint8_t id);

// Row -> child-screen mapping for list screens.
struct MenuListDef {
  uint8_t screenId;
  uint8_t rowCount;
  const uint8_t *children; // rowCount screen ids to open on Enter
};

extern const MenuListDef kMenuLists[];
extern const uint8_t kMenuListCount;

const MenuListDef *menuListFor(uint8_t screenId);

// The screen a list row opens (0 = none / out of range).
uint8_t menuListChild(uint8_t screenId, uint8_t row);

} // namespace ui
} // namespace nsg

#endif // NSG_UI_MENU_TREE_H