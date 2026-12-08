#ifndef MENU_DEFINITION_H
#define MENU_DEFINITION_H

#include "MenuCallbacks.h"
#include <LCDMenuLib2.h>

// LCDML_setup(N) uses N as last_element_id: ids must be contiguous 0..N,
// each with an LCDML_add (the func/lang tables are generated per id 0..N)
#define _LCDML_DISP_cnt 56

// ROOT
LCDML_add(0, LCDML_0, 1, "Patch", NULL);
LCDML_add(1, LCDML_0_1, 1, "Load", UI_func_patch_load);
LCDML_add(2, LCDML_0_1, 2, "Save", UI_func_patch_save);
LCDML_add(3, LCDML_0, 2, "Players", NULL);
LCDML_add(4, LCDML_0_2, 1, "Volume", UI_func_parameter_page);
LCDML_add(5, LCDML_0_2, 2, "Pan", UI_func_parameter_page);
LCDML_add(6, LCDML_0_2, 3, "Speed", UI_func_parameter_page);
LCDML_add(7, LCDML_0_2, 4, "Loop Start", UI_func_parameter_page);
LCDML_add(8, LCDML_0_2, 5, "Loop End", UI_func_parameter_page);
LCDML_add(9, LCDML_0_2, 6, "Loop Crossfade", UI_func_parameter_page);
LCDML_add(10, LCDML_0_2, 7, "Loop Enabled", UI_func_parameter_page);
LCDML_add(11, LCDML_0_2, 8, "Sample Start", UI_func_parameter_page);
LCDML_add(12, LCDML_0_2, 9, "Sample End", UI_func_parameter_page);
LCDML_add(13, LCDML_0_2, 10, "CV Enabled", UI_func_parameter_page);
LCDML_add(30, LCDML_0_2, 11, "Overview", UI_func_slides_view);

LCDML_add(14, LCDML_0, 3, "Effects", NULL);
LCDML_add(15, LCDML_0_3, 1, "Reverb", NULL);
LCDML_add(16, LCDML_0_3_1, 1, "Time", UI_func_parameter_page);
LCDML_add(17, LCDML_0_3_1, 2, "Level", UI_func_parameter_page);
LCDML_add(18, LCDML_0_3_1, 3, "Damping", UI_func_parameter_page);
LCDML_add(19, LCDML_0_3, 2, "Send", UI_func_parameter_page);
LCDML_add(22, LCDML_0_3, 3, "I2S2 FX Send", UI_func_parameter_page);
LCDML_add(24, LCDML_0_3, 4, "USB FX Send", UI_func_parameter_page);
LCDML_add(31, LCDML_0_3, 5, "Overview", UI_func_slides_view);

LCDML_add(25, LCDML_0, 4, "Inputs", NULL);
LCDML_add(20, LCDML_0_4, 1, "Input Gain", UI_func_parameter_page);
LCDML_add(21, LCDML_0_4, 2, "I2S2 Volume", UI_func_parameter_page);
LCDML_add(23, LCDML_0_4, 3, "USB Volume", UI_func_parameter_page);
LCDML_add(32, LCDML_0_4, 4, "Overview", UI_func_slides_view);

// Control Map (base menu) = overview + hardware select for customization
LCDML_add(28, LCDML_0, 5, "Control Map", NULL);
LCDML_add(29, LCDML_0_5, 1, "Overview", UI_func_slides_view);
// 24 customizable controls, display order Slide 1-10, Pot 1-5, Switch 1-3,
// Trig 1-2, CV 1-4 (id 33+i maps to control index CONTROL_ORDER[i])
LCDML_add(33, LCDML_0_5, 2, "Slide 1", UI_func_map_edit_control);
LCDML_add(34, LCDML_0_5, 3, "Slide 2", UI_func_map_edit_control);
LCDML_add(35, LCDML_0_5, 4, "Slide 3", UI_func_map_edit_control);
LCDML_add(36, LCDML_0_5, 5, "Slide 4", UI_func_map_edit_control);
LCDML_add(37, LCDML_0_5, 6, "Slide 5", UI_func_map_edit_control);
LCDML_add(38, LCDML_0_5, 7, "Slide 6", UI_func_map_edit_control);
LCDML_add(39, LCDML_0_5, 8, "Slide 7", UI_func_map_edit_control);
LCDML_add(40, LCDML_0_5, 9, "Slide 8", UI_func_map_edit_control);
LCDML_add(41, LCDML_0_5, 10, "Slide 9", UI_func_map_edit_control);
LCDML_add(42, LCDML_0_5, 11, "Slide 10", UI_func_map_edit_control);
LCDML_add(43, LCDML_0_5, 12, "Pot 1", UI_func_map_edit_control);
LCDML_add(44, LCDML_0_5, 13, "Pot 2", UI_func_map_edit_control);
LCDML_add(45, LCDML_0_5, 14, "Pot 3", UI_func_map_edit_control);
LCDML_add(46, LCDML_0_5, 15, "Pot 4", UI_func_map_edit_control);
LCDML_add(47, LCDML_0_5, 16, "Pot 5", UI_func_map_edit_control);
LCDML_add(48, LCDML_0_5, 17, "Switch 1", UI_func_map_edit_control);
LCDML_add(49, LCDML_0_5, 18, "Switch 2", UI_func_map_edit_control);
LCDML_add(50, LCDML_0_5, 19, "Switch 3", UI_func_map_edit_control);
LCDML_add(51, LCDML_0_5, 20, "Trig 1", UI_func_map_edit_control);
LCDML_add(52, LCDML_0_5, 21, "Trig 2", UI_func_map_edit_control);
LCDML_add(53, LCDML_0_5, 22, "CV 1", UI_func_map_edit_control);
LCDML_add(54, LCDML_0_5, 23, "CV 2", UI_func_map_edit_control);
LCDML_add(55, LCDML_0_5, 24, "CV 3", UI_func_map_edit_control);
LCDML_add(56, LCDML_0_5, 25, "CV 4", UI_func_map_edit_control);

LCDML_add(26, LCDML_0, 6, "MIDI Channel", UI_func_midi_channel);
LCDML_add(27, LCDML_0, 7, "Save Settings", UI_func_save_settings);

LCDML_createMenu(_LCDML_DISP_cnt);

#endif
