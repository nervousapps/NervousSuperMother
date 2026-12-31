// Host tests for the pure control-map model (src/ControlMap.h): the
// 14-entry Daisy Seed3 inventory, labels, validity rules, factory defaults,
// CV role suggestions and active-entry resolution. Persistence
// (ControlMap.cpp) and the dispatchers are target-only.

#include <unity.h>
#include <string.h>

#include "ControlMap.h"
// The native env builds src/ParametersFormat.cpp for every test (see
// platformio.ini build_src_filter); its fn pointers need the stubs.
#include "param_wiring_stubs.h"

void setUp(void) {}
void tearDown(void) {}

// ---- inventory ----

static void test_inventory_is_14_entries(void) {
  TEST_ASSERT_EQUAL_INT(14, NB_CONTROLS);
  TEST_ASSERT_EQUAL_INT(NB_CONTROLS,
                        NB_POTS + NB_SLIDERS + NB_CVS + NB_ENC_SWITCHES);
  TEST_ASSERT_EQUAL_INT(4, NB_POTS);
  TEST_ASSERT_EQUAL_INT(4, NB_SLIDERS);
  TEST_ASSERT_EQUAL_INT(4, NB_CVS);
  TEST_ASSERT_EQUAL_INT(2, NB_ENC_SWITCHES);
}

static void test_control_labels(void) {
  char buf[8];
  controlLabel(0, buf);
  TEST_ASSERT_EQUAL_STRING("P1", buf);
  controlLabel(3, buf);
  TEST_ASSERT_EQUAL_STRING("P4", buf);
  controlLabel(4, buf);
  TEST_ASSERT_EQUAL_STRING("S1", buf);
  controlLabel(7, buf);
  TEST_ASSERT_EQUAL_STRING("S4", buf);
  controlLabel(8, buf);
  TEST_ASSERT_EQUAL_STRING("CV1", buf);
  controlLabel(11, buf);
  TEST_ASSERT_EQUAL_STRING("CV4", buf);
  controlLabel(12, buf);
  TEST_ASSERT_EQUAL_STRING("E1", buf);
  controlLabel(13, buf);
  TEST_ASSERT_EQUAL_STRING("E2", buf);
}

// ---- defaults ----

static void test_defaults_shape(void) {
  ControlMap m;
  defaultsControlMap(m);
  TEST_ASSERT_EQUAL_HEX16(CONTROL_MAP_MAGIC, m.magic);
  TEST_ASSERT_EQUAL_UINT8(CONTROL_MAP_VERSION, m.version);
  TEST_ASSERT_EQUAL_UINT8(4, m.version); // the Seed3 inventory version

  // POT1 = auto-pan speed (plan-locked factory pair).
  TEST_ASSERT_EQUAL_UINT8(PARAM_PAN_SPEED, m.controls[0].target);
  TEST_ASSERT_EQUAL_INT8(-1, m.controls[0].player);
  // POT2-4 = active FX/bus levels.
  TEST_ASSERT_EQUAL_UINT8(PARAM_I2S2_FX_SEND, m.controls[1].target);
  TEST_ASSERT_EQUAL_UINT8(PARAM_FX_SEND, m.controls[2].target);
  TEST_ASSERT_EQUAL_UINT8(PARAM_REVERB_LEVEL, m.controls[3].target);
  // SLIDE1-4 -> P1: STA, END, SPD, VOL.
  TEST_ASSERT_EQUAL_UINT8(11, m.controls[4].target);
  TEST_ASSERT_EQUAL_INT8(0, m.controls[4].player);
  TEST_ASSERT_EQUAL_UINT8(12, m.controls[5].target);
  TEST_ASSERT_EQUAL_UINT8(PARAM_SPEED, m.controls[6].target);
  TEST_ASSERT_EQUAL_UINT8(PARAM_VOLUME, m.controls[7].target);
  // CV1-4 -> speed P1-P4.
  for (int i = 0; i < 4; i++) {
    TEST_ASSERT_EQUAL_UINT8(PARAM_SPEED, m.controls[8 + i].target);
    TEST_ASSERT_EQUAL_INT8(i, m.controls[8 + i].player);
  }
  // ENC1_SW = auto-pan mode (SW1's successor), ENC2_SW unmapped.
  TEST_ASSERT_EQUAL_UINT8(PARAM_PAN_MODE, m.controls[12].target);
  TEST_ASSERT_EQUAL_UINT8(TARGET_NONE, m.controls[13].target);
}

// ---- validity ----

static void test_pot_and_slider_targets_exclude_actions(void) {
  TEST_ASSERT_FALSE(targetValidForControl(0, TARGET_PLAY));
  TEST_ASSERT_FALSE(targetValidForControl(7, TARGET_STOP));
  TEST_ASSERT_TRUE(targetValidForControl(0, PARAM_VOLUME));
  TEST_ASSERT_TRUE(targetValidForControl(4, PARAM_PAN_MODE)); // boolean ok
  TEST_ASSERT_TRUE(targetValidForControl(2, TARGET_NONE));
}

static void test_encoder_switch_targets_allow_actions(void) {
  TEST_ASSERT_TRUE(targetValidForControl(12, TARGET_PLAY));
  TEST_ASSERT_TRUE(targetValidForControl(13, TARGET_STOP));
  TEST_ASSERT_TRUE(targetValidForControl(12, TARGET_NONE));
  TEST_ASSERT_TRUE(targetValidForControl(13, PARAM_PAN_MODE));
}

static void test_cv_targets_allow_everything(void) {
  TEST_ASSERT_TRUE(targetValidForControl(8, TARGET_PLAY));
  TEST_ASSERT_TRUE(targetValidForControl(9, TARGET_STOP));
  TEST_ASSERT_TRUE(targetValidForControl(10, PARAM_VOLUME));
  TEST_ASSERT_TRUE(targetValidForControl(11, TARGET_NONE));
}

// ---- CV role suggestions (plan §3) ----

static void test_cv_role_suggestions(void) {
  TEST_ASSERT_EQUAL_UINT8(CV_ROLE_TRIGGER,
                          cvRoleSuggestionForTarget(TARGET_PLAY));
  TEST_ASSERT_EQUAL_UINT8(CV_ROLE_TRIGGER,
                          cvRoleSuggestionForTarget(TARGET_STOP));
  TEST_ASSERT_EQUAL_UINT8(CV_ROLE_TRIGGER,
                          cvRoleSuggestionForTarget(PARAM_CV_ENABLE));
  TEST_ASSERT_EQUAL_UINT8(CV_ROLE_CV,
                          cvRoleSuggestionForTarget(PARAM_VOLUME));
  TEST_ASSERT_EQUAL_UINT8(CV_ROLE_CV,
                          cvRoleSuggestionForTarget(PARAM_SPEED));
  TEST_ASSERT_EQUAL_UINT8(CV_ROLE_CV, cvRoleSuggestionForTarget(TARGET_NONE));
}

// ---- active-entry resolution ----

static void test_active_entries_follow_user_map_without_menu(void) {
  ControlMap saved = controlMap(); // restore after the test
  defaultsControlMap(controlMap());

  ui().setInMenu(false);
  ui().setActivePage(0);

  ControlMapEntry s = activeSliderEntry(0);
  TEST_ASSERT_EQUAL_UINT8(11, s.target); // SLIDE1 = STA P1
  ControlMapEntry p = activePotEntry(0);
  TEST_ASSERT_EQUAL_UINT8(PARAM_PAN_SPEED, p.target); // POT1

  // Out-of-range indices are refused, not wrapped.
  TEST_ASSERT_EQUAL_UINT8(TARGET_NONE, activeSliderEntry(4).target);
  TEST_ASSERT_EQUAL_UINT8(TARGET_NONE, activePotEntry(4).target);

  controlMap() = saved;
}

static void test_open_page_overrides_sliders_only(void) {
  ControlMap saved = controlMap();
  defaultsControlMap(controlMap());

  // Page 4 (the Volume page) carries a generated slider map.
  const ControlMapEntry *pm = pageSliderMapFor(PARAM_VOLUME);
  TEST_ASSERT_NOT_NULL(pm);

  ui().setInMenu(true);
  ui().setActivePage(PARAM_VOLUME);

  ControlMapEntry s0 = activeSliderEntry(0);
  TEST_ASSERT_EQUAL_UINT8(pm[0].target, s0.target);
  TEST_ASSERT_EQUAL_INT8(pm[0].player, s0.player);

  // Pots keep the user map even while a page is open.
  ControlMapEntry p0 = activePotEntry(0);
  TEST_ASSERT_EQUAL_UINT8(PARAM_PAN_SPEED, p0.target);

  ui().setInMenu(false);
  ui().setActivePage(0);
  controlMap() = saved;
}

static void test_map_player_resolution(void) {
  ControlMapEntry global = {PARAM_VOLUME, -1};
  ControlMapEntry scoped = {PARAM_VOLUME, 5};
  appState().playerIndex = 3;
  TEST_ASSERT_EQUAL_INT(3, mapPlayerOf(global)); // falls back to selection
  TEST_ASSERT_EQUAL_INT(5, mapPlayerOf(scoped)); // explicit player wins
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_inventory_is_14_entries);
  RUN_TEST(test_control_labels);
  RUN_TEST(test_defaults_shape);
  RUN_TEST(test_pot_and_slider_targets_exclude_actions);
  RUN_TEST(test_encoder_switch_targets_allow_actions);
  RUN_TEST(test_cv_targets_allow_everything);
  RUN_TEST(test_cv_role_suggestions);
  RUN_TEST(test_active_entries_follow_user_map_without_menu);
  RUN_TEST(test_open_page_overrides_sliders_only);
  RUN_TEST(test_map_player_resolution);
  return UNITY_END();
}