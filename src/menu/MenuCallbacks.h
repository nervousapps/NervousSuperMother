#ifndef MENU_CALLBACKS_H
#define MENU_CALLBACKS_H

#include <Arduino.h>
#include <LCDMenuLib2.h>

// One shared callback for all 19 parameter pages (see src/Parameters.h)
void UI_func_parameter_page(uint8_t param);

// Patch callbacks
void UI_func_patch_load(uint8_t param);
void UI_func_patch_save(uint8_t param);

// Settings callback
void UI_func_save_settings(uint8_t param);
void UI_func_midi_channel(uint8_t param);

void UI_menuRefreshHardwareParameter(uint8_t functionId);

// Control map UI: Slides view (effective slider map) + per-control editor
void UI_func_slides_view(uint8_t param);
void UI_func_map_edit_control(uint8_t param);

// "Samples" menu function id (see MenuDefinition.h): folder list -> sample
// list -> load into the player whose number is selected/locked with ENC1.
static const uint8_t SAMPLE_MENU_ID = 145;

// Samples menu flow. ENC1 (turn) picks the player number, ENC1 press selects
// (inverts) / deselects it; ENC2 scrolls folders/samples; ENC2 press loads a
// sample (flashes "X" 3x at the player-number spot if none is selected).
void UI_func_sample_select(uint8_t param);

// "Players" submenu id (see MenuDefinition.h): the parameter-page list. The
// firmware boots here; ENC1 selects the player on it, like in Samples.
static const uint8_t PLAYERS_MENU_ID = 3;

// Col 17 row 1, the shared player-number spot (see display_covenant.h): the
// clip-load spinner and the "sample loaded" OK flash own it first, then the
// selected player number (inverted while the player is locked). Shared by the
// Samples menu and the Players list.
void drawMenuPlayerNumber(bool flashingX);

// Players parameter list: the selected player does not have this parameter
// (the clip-only parameters need the EXTMEM players 0-3). Pure predicate —
// the list shows it as an "x" mark (lcdml_menu_display) and refuses Enter on
// it (UI_playersListRowBlocked below).
bool UI_playerLacksParam(uint8_t pageId);
bool UI_playersListDisplayed();  // the Players list is the displayed screen
bool UI_playersListRowBlocked(); // cursor row unavailable for the player
void UI_playersListDrawNumber(); // col 17 row 1: "X" while flashing, else the number
void UI_playersListFlashStart(); // refused Enter: 3x "X" at the player-number spot
void UI_playersListTick();       // per-loop flash timer + redraws (lcdml_menu_control)

#endif