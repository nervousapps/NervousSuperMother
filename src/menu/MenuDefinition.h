#ifndef MENU_DEFINITION_H
#define MENU_DEFINITION_H

#include "MenuCallbacks.h"
#include <LCDMenuLib2.h>

// LCDML_setup(N) uses N as last_element_id: ids must be contiguous 0..N,
// each with an LCDML_add (the func/lang tables are generated per id 0..N)
#define _LCDML_DISP_cnt 145

// ROOT
LCDML_add(0, LCDML_0, 1, "Patch", NULL);
LCDML_add(1, LCDML_0_1, 1, "Load", UI_func_patch_load);
LCDML_add(2, LCDML_0_1, 2, "Save", UI_func_patch_save);
LCDML_add(3, LCDML_0, 2, "Players", NULL);
// Samples -> folder list then sample list; ENC1 picks/locks the player number
// (0-7), ENC2 scrolls the list. Loads the chosen sample into the locked
// player; flashes "X" 3x if no player is selected.
LCDML_add(145, LCDML_0, 8, "Samples", UI_func_sample_select);
// Players -> P1..P8 (one level to pick the player) -> the 10 parameter
// pages for that player. ids: 57+i player submenus, 65+p*10+k pages.
LCDML_add(57, LCDML_0_2, 1, "P1", NULL);
LCDML_add(65, LCDML_0_2_1, 1, "Volume", UI_func_parameter_page);
LCDML_add(66, LCDML_0_2_1, 2, "Pan", UI_func_parameter_page);
LCDML_add(67, LCDML_0_2_1, 3, "Speed", UI_func_parameter_page);
LCDML_add(68, LCDML_0_2_1, 4, "Loop Start", UI_func_parameter_page);
LCDML_add(69, LCDML_0_2_1, 5, "Loop End", UI_func_parameter_page);
LCDML_add(70, LCDML_0_2_1, 6, "Loop Crossfade", UI_func_parameter_page);
LCDML_add(71, LCDML_0_2_1, 7, "Loop Enabled", UI_func_parameter_page);
LCDML_add(72, LCDML_0_2_1, 8, "Sample Start", UI_func_parameter_page);
LCDML_add(73, LCDML_0_2_1, 9, "Sample End", UI_func_parameter_page);
LCDML_add(74, LCDML_0_2_1, 10, "CV Enabled", UI_func_parameter_page);
LCDML_add(58, LCDML_0_2, 2, "P2", NULL);
LCDML_add(75, LCDML_0_2_2, 1, "Volume", UI_func_parameter_page);
LCDML_add(76, LCDML_0_2_2, 2, "Pan", UI_func_parameter_page);
LCDML_add(77, LCDML_0_2_2, 3, "Speed", UI_func_parameter_page);
LCDML_add(78, LCDML_0_2_2, 4, "Loop Start", UI_func_parameter_page);
LCDML_add(79, LCDML_0_2_2, 5, "Loop End", UI_func_parameter_page);
LCDML_add(80, LCDML_0_2_2, 6, "Loop Crossfade", UI_func_parameter_page);
LCDML_add(81, LCDML_0_2_2, 7, "Loop Enabled", UI_func_parameter_page);
LCDML_add(82, LCDML_0_2_2, 8, "Sample Start", UI_func_parameter_page);
LCDML_add(83, LCDML_0_2_2, 9, "Sample End", UI_func_parameter_page);
LCDML_add(84, LCDML_0_2_2, 10, "CV Enabled", UI_func_parameter_page);
LCDML_add(59, LCDML_0_2, 3, "P3", NULL);
LCDML_add(85, LCDML_0_2_3, 1, "Volume", UI_func_parameter_page);
LCDML_add(86, LCDML_0_2_3, 2, "Pan", UI_func_parameter_page);
LCDML_add(87, LCDML_0_2_3, 3, "Speed", UI_func_parameter_page);
LCDML_add(88, LCDML_0_2_3, 4, "Loop Start", UI_func_parameter_page);
LCDML_add(89, LCDML_0_2_3, 5, "Loop End", UI_func_parameter_page);
LCDML_add(90, LCDML_0_2_3, 6, "Loop Crossfade", UI_func_parameter_page);
LCDML_add(91, LCDML_0_2_3, 7, "Loop Enabled", UI_func_parameter_page);
LCDML_add(92, LCDML_0_2_3, 8, "Sample Start", UI_func_parameter_page);
LCDML_add(93, LCDML_0_2_3, 9, "Sample End", UI_func_parameter_page);
LCDML_add(94, LCDML_0_2_3, 10, "CV Enabled", UI_func_parameter_page);
LCDML_add(60, LCDML_0_2, 4, "P4", NULL);
LCDML_add(95, LCDML_0_2_4, 1, "Volume", UI_func_parameter_page);
LCDML_add(96, LCDML_0_2_4, 2, "Pan", UI_func_parameter_page);
LCDML_add(97, LCDML_0_2_4, 3, "Speed", UI_func_parameter_page);
LCDML_add(98, LCDML_0_2_4, 4, "Loop Start", UI_func_parameter_page);
LCDML_add(99, LCDML_0_2_4, 5, "Loop End", UI_func_parameter_page);
LCDML_add(100, LCDML_0_2_4, 6, "Loop Crossfade", UI_func_parameter_page);
LCDML_add(101, LCDML_0_2_4, 7, "Loop Enabled", UI_func_parameter_page);
LCDML_add(102, LCDML_0_2_4, 8, "Sample Start", UI_func_parameter_page);
LCDML_add(103, LCDML_0_2_4, 9, "Sample End", UI_func_parameter_page);
LCDML_add(104, LCDML_0_2_4, 10, "CV Enabled", UI_func_parameter_page);
LCDML_add(61, LCDML_0_2, 5, "P5", NULL);
LCDML_add(105, LCDML_0_2_5, 1, "Volume", UI_func_parameter_page);
LCDML_add(106, LCDML_0_2_5, 2, "Pan", UI_func_parameter_page);
LCDML_add(107, LCDML_0_2_5, 3, "Speed", UI_func_parameter_page);
LCDML_add(108, LCDML_0_2_5, 4, "Loop Start", UI_func_parameter_page);
LCDML_add(109, LCDML_0_2_5, 5, "Loop End", UI_func_parameter_page);
LCDML_add(110, LCDML_0_2_5, 6, "Loop Crossfade", UI_func_parameter_page);
LCDML_add(111, LCDML_0_2_5, 7, "Loop Enabled", UI_func_parameter_page);
LCDML_add(112, LCDML_0_2_5, 8, "Sample Start", UI_func_parameter_page);
LCDML_add(113, LCDML_0_2_5, 9, "Sample End", UI_func_parameter_page);
LCDML_add(114, LCDML_0_2_5, 10, "CV Enabled", UI_func_parameter_page);
LCDML_add(62, LCDML_0_2, 6, "P6", NULL);
LCDML_add(115, LCDML_0_2_6, 1, "Volume", UI_func_parameter_page);
LCDML_add(116, LCDML_0_2_6, 2, "Pan", UI_func_parameter_page);
LCDML_add(117, LCDML_0_2_6, 3, "Speed", UI_func_parameter_page);
LCDML_add(118, LCDML_0_2_6, 4, "Loop Start", UI_func_parameter_page);
LCDML_add(119, LCDML_0_2_6, 5, "Loop End", UI_func_parameter_page);
LCDML_add(120, LCDML_0_2_6, 6, "Loop Crossfade", UI_func_parameter_page);
LCDML_add(121, LCDML_0_2_6, 7, "Loop Enabled", UI_func_parameter_page);
LCDML_add(122, LCDML_0_2_6, 8, "Sample Start", UI_func_parameter_page);
LCDML_add(123, LCDML_0_2_6, 9, "Sample End", UI_func_parameter_page);
LCDML_add(124, LCDML_0_2_6, 10, "CV Enabled", UI_func_parameter_page);
LCDML_add(63, LCDML_0_2, 7, "P7", NULL);
LCDML_add(125, LCDML_0_2_7, 1, "Volume", UI_func_parameter_page);
LCDML_add(126, LCDML_0_2_7, 2, "Pan", UI_func_parameter_page);
LCDML_add(127, LCDML_0_2_7, 3, "Speed", UI_func_parameter_page);
LCDML_add(128, LCDML_0_2_7, 4, "Loop Start", UI_func_parameter_page);
LCDML_add(129, LCDML_0_2_7, 5, "Loop End", UI_func_parameter_page);
LCDML_add(130, LCDML_0_2_7, 6, "Loop Crossfade", UI_func_parameter_page);
LCDML_add(131, LCDML_0_2_7, 7, "Loop Enabled", UI_func_parameter_page);
LCDML_add(132, LCDML_0_2_7, 8, "Sample Start", UI_func_parameter_page);
LCDML_add(133, LCDML_0_2_7, 9, "Sample End", UI_func_parameter_page);
LCDML_add(134, LCDML_0_2_7, 10, "CV Enabled", UI_func_parameter_page);
LCDML_add(64, LCDML_0_2, 8, "P8", NULL);
LCDML_add(135, LCDML_0_2_8, 1, "Volume", UI_func_parameter_page);
LCDML_add(136, LCDML_0_2_8, 2, "Pan", UI_func_parameter_page);
LCDML_add(137, LCDML_0_2_8, 3, "Speed", UI_func_parameter_page);
LCDML_add(138, LCDML_0_2_8, 4, "Loop Start", UI_func_parameter_page);
LCDML_add(139, LCDML_0_2_8, 5, "Loop End", UI_func_parameter_page);
LCDML_add(140, LCDML_0_2_8, 6, "Loop Crossfade", UI_func_parameter_page);
LCDML_add(141, LCDML_0_2_8, 7, "Loop Enabled", UI_func_parameter_page);
LCDML_add(142, LCDML_0_2_8, 8, "Sample Start", UI_func_parameter_page);
LCDML_add(143, LCDML_0_2_8, 9, "Sample End", UI_func_parameter_page);
LCDML_add(144, LCDML_0_2_8, 10, "CV Enabled", UI_func_parameter_page);
LCDML_add(30, LCDML_0_2, 9, "Overview", UI_func_slides_view);
// Ids 4-13 stay registered for id contiguity but are hidden: the per-player
// submenus above replace the old flat Players parameter list.
static bool lcdmlHidden() {
  return false;
}
LCDML_addAdvanced(4, LCDML_0_2, 10, lcdmlHidden, "-", NULL, 0, _LCDML_TYPE_default);
LCDML_addAdvanced(5, LCDML_0_2, 11, lcdmlHidden, "-", NULL, 0, _LCDML_TYPE_default);
LCDML_addAdvanced(6, LCDML_0_2, 12, lcdmlHidden, "-", NULL, 0, _LCDML_TYPE_default);
LCDML_addAdvanced(7, LCDML_0_2, 13, lcdmlHidden, "-", NULL, 0, _LCDML_TYPE_default);
LCDML_addAdvanced(8, LCDML_0_2, 14, lcdmlHidden, "-", NULL, 0, _LCDML_TYPE_default);
LCDML_addAdvanced(9, LCDML_0_2, 15, lcdmlHidden, "-", NULL, 0, _LCDML_TYPE_default);
LCDML_addAdvanced(10, LCDML_0_2, 16, lcdmlHidden, "-", NULL, 0, _LCDML_TYPE_default);
LCDML_addAdvanced(11, LCDML_0_2, 17, lcdmlHidden, "-", NULL, 0, _LCDML_TYPE_default);
LCDML_addAdvanced(12, LCDML_0_2, 18, lcdmlHidden, "-", NULL, 0, _LCDML_TYPE_default);
LCDML_addAdvanced(13, LCDML_0_2, 19, lcdmlHidden, "-", NULL, 0, _LCDML_TYPE_default);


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
