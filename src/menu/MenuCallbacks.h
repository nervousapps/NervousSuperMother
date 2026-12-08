#ifndef MENU_CALLBACKS_H
#define MENU_CALLBACKS_H

#include <Arduino.h>
#include <LCDMenuLib2.h>

// SamplePlayer callbacks
void UI_func_player_volume(uint8_t param);
void UI_func_player_pan(uint8_t param);
void UI_func_player_speed(uint8_t param);
void UI_func_loop_start(uint8_t param);
void UI_func_loop_end(uint8_t param);
void UI_func_loop_crossfade(uint8_t param);
void UI_func_loop_enabled(uint8_t param);
void UI_func_sample_start(uint8_t param);
void UI_func_sample_end(uint8_t param);
void UI_func_cv_enabled(uint8_t param);
void UI_func_patch_load(uint8_t param);
void UI_func_patch_save(uint8_t param);

// Effects callbacks
void UI_func_reverb_time(uint8_t param);
void UI_func_reverb_level(uint8_t param);
void UI_func_reverb_damping(uint8_t param);
void UI_func_fx_send(uint8_t param);
void UI_func_i2s2_fx_send(uint8_t param);
void UI_func_usb_fx_send(uint8_t param);

// Inputs callbacks
void UI_func_input_gain(uint8_t param);
void UI_func_i2s2_volume(uint8_t param);
void UI_func_usb_volume(uint8_t param);

// Settings callback
void UI_func_save_settings(uint8_t param);
void UI_func_midi_channel(uint8_t param);

// Main screen callback
void UI_func_main_screen(uint8_t param);
bool UI_menuFunctionHasPlayer(uint8_t functionId);
void UI_menuSelectPlayer(uint8_t playerIndex);
void UI_menuRefreshHardwareParameter(uint8_t functionId);
bool UI_menuFunctionHasSliderRemap(uint8_t functionId);

// Control map UI: Slides view (effective slider map) + per-control editor
void UI_func_slides_view(uint8_t param);
void UI_func_map_edit_control(uint8_t param);

#endif