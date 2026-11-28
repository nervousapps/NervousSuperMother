#ifndef MENU_DEFINITION_H
#define MENU_DEFINITION_H

#include "MenuCallbacks.h"
#include <LCDMenuLib2.h>

#define _LCDML_DISP_cnt 27

// ROOT
LCDML_add(0, LCDML_0, 1, "Patch", NULL);
LCDML_add(1, LCDML_0_1, 1, "Load", UI_func_patch_load);
LCDML_add(2, LCDML_0_1, 2, "Save", UI_func_patch_save);
LCDML_add(3, LCDML_0, 2, "Players", NULL);
LCDML_add(4, LCDML_0_2, 1, "Volume", UI_func_player_volume);
LCDML_add(5, LCDML_0_2, 2, "Pan", UI_func_player_pan);
LCDML_add(6, LCDML_0_2, 3, "Speed", UI_func_player_speed);
LCDML_add(7, LCDML_0_2, 4, "Loop Start", UI_func_loop_start);
LCDML_add(8, LCDML_0_2, 5, "Loop End", UI_func_loop_end);
LCDML_add(9, LCDML_0_2, 6, "Loop Crossfade", UI_func_loop_crossfade);
LCDML_add(10, LCDML_0_2, 7, "Loop Enabled", UI_func_loop_enabled);
LCDML_add(11, LCDML_0_2, 8, "Sample Start", UI_func_sample_start);
LCDML_add(12, LCDML_0_2, 9, "Sample End", UI_func_sample_end);
LCDML_add(13, LCDML_0_2, 10, "CV Enabled", UI_func_cv_enabled);

LCDML_add(14, LCDML_0, 3, "Effects", NULL);
LCDML_add(15, LCDML_0_3, 1, "Reverb", NULL);
LCDML_add(16, LCDML_0_3_1, 1, "Time", UI_func_reverb_time);
LCDML_add(17, LCDML_0_3_1, 2, "Level", UI_func_reverb_level);
LCDML_add(18, LCDML_0_3_1, 3, "Damping", UI_func_reverb_damping);
LCDML_add(19, LCDML_0_3, 2, "Send", UI_func_fx_send);
LCDML_add(22, LCDML_0_3, 3, "I2S2 FX Send", UI_func_i2s2_fx_send);
LCDML_add(24, LCDML_0_3, 4, "USB FX Send", UI_func_usb_fx_send);

LCDML_add(25, LCDML_0, 4, "Inputs", NULL);
LCDML_add(20, LCDML_0_4, 1, "Input Gain", UI_func_input_gain);
LCDML_add(21, LCDML_0_4, 2, "I2S2 Volume", UI_func_i2s2_volume);
LCDML_add(23, LCDML_0_4, 3, "USB Volume", UI_func_usb_volume);

LCDML_add(26, LCDML_0, 5, "MIDI Channel", UI_func_midi_channel);
LCDML_add(27, LCDML_0, 6, "Save Settings", UI_func_save_settings);

LCDML_createMenu(_LCDML_DISP_cnt);

#endif