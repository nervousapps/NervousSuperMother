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

#endif