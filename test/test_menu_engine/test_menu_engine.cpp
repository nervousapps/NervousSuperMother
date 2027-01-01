// Host tests for the pure menu engine (src/ui/MenuEngine.h + MenuTree).
// The engine owns the screen stack, the list cursor + scroll window, the
// encoder contract derivation, the player lock (via ui()) and event routing;
// these tests drive it with injected encoder/switch events and hook calls —
// no hardware, no rendering.

#include <unity.h>

#include "MenuEngine.h"
#include "param_wiring_stubs.h"

using namespace nsg::ui;

// ---- hook recording ----

struct HookLog {
  int contractChanged = 0;
  uint8_t lastContractScreen = 0;
  EncoderRole lastEnc0 = ENC_ROLE_NONE;
  EncoderRole lastEnc1 = ENC_ROLE_NONE;
  int playerSelected = 0;
  int lastPlayer = -1;
  int pageValueChanged = 0;
  uint8_t lastPageScreen = 0;
  long lastPageValue = 0;
  int listEnterVetoes = 0;
  bool vetoResult = false;
  int actionEvents = 0;
  uint8_t lastActionScreen = 0;
  uint8_t lastActionType = 0;
  int screenOpened = 0;
  uint8_t lastOpened = 0;
  int screenClosed = 0;
  uint8_t lastClosed = 0;
};

static HookLog g_log;
static MenuEngineHooks g_hooks;

static void onContractChanged(const UiContract &c, uint8_t screenId) {
  g_log.contractChanged++;
  g_log.lastContractScreen = screenId;
  g_log.lastEnc0 = c.enc0;
  g_log.lastEnc1 = c.enc1;
}
static void onPlayerSelected(int player) {
  g_log.playerSelected++;
  g_log.lastPlayer = player;
}
static void onPageValueChanged(uint8_t screenId, long value) {
  g_log.pageValueChanged++;
  g_log.lastPageScreen = screenId;
  g_log.lastPageValue = value;
}
static bool onListEnterVeto(uint8_t, uint8_t) {
  g_log.listEnterVetoes++;
  return g_log.vetoResult;
}
static bool onActionEvent(uint8_t screenId, const MenuEvent &ev) {
  g_log.actionEvents++;
  g_log.lastActionScreen = screenId;
  g_log.lastActionType = ev.type;
  return true; // actions consume everything in these tests
}
static void onScreenOpened(uint8_t screenId) {
  g_log.screenOpened++;
  g_log.lastOpened = screenId;
}
static void onScreenClosed(uint8_t screenId) {
  g_log.screenClosed++;
  g_log.lastClosed = screenId;
}

static void resetHooks() {
  g_log = HookLog();
  g_hooks.contractChanged = onContractChanged;
  g_hooks.playerSelected = onPlayerSelected;
  g_hooks.pageValueChanged = onPageValueChanged;
  g_hooks.listEnterVeto = onListEnterVeto;
  g_hooks.actionEvent = onActionEvent;
  g_hooks.screenOpened = onScreenOpened;
  g_hooks.screenClosed = onScreenClosed;
}

void setUp(void) {
  resetHooks();
  menu().setHooks(g_hooks);
  ui().setInMenu(false);
  ui().unlockPlayer();
  menu().init(SCREEN_PLAYERS); // the T41 boot screen
  g_log = HookLog();           // drop the init-time hook calls
  // Re-register after the log reset (setHooks copies the struct).
  menu().setHooks(g_hooks);
}
void tearDown(void) {}

// ---- boot + structure ----

static void test_boots_into_players_with_root_above(void) {
  TEST_ASSERT_EQUAL_UINT8(SCREEN_PLAYERS, menu().current());
  TEST_ASSERT_TRUE(menu().isList());
  // Back reaches the root.
  menu().back();
  TEST_ASSERT_EQUAL_UINT8(SCREEN_ROOT, menu().current());
  // Back at the root is a no-op.
  menu().back();
  TEST_ASSERT_EQUAL_UINT8(SCREEN_ROOT, menu().current());
}

static void test_screen_table_structure(void) {
  // The T41 structure, preserved: row counts + first children.
  const MenuScreenDef *root = menuScreenDef(SCREEN_ROOT);
  TEST_ASSERT_EQUAL_UINT8(SCREEN_KIND_LIST, root->kind);
  TEST_ASSERT_EQUAL_UINT8(8, root->rowCount);
  TEST_ASSERT_EQUAL_UINT8(SCREEN_PATCH, menuListChild(SCREEN_ROOT, 0));
  TEST_ASSERT_EQUAL_UINT8(SCREEN_PLAYERS, menuListChild(SCREEN_ROOT, 1));
  TEST_ASSERT_EQUAL_UINT8(SCREEN_SAMPLES, menuListChild(SCREEN_ROOT, 7));

  const MenuScreenDef *players = menuScreenDef(SCREEN_PLAYERS);
  TEST_ASSERT_EQUAL_UINT8(11, players->rowCount); // Overview + 10 pages
  TEST_ASSERT_EQUAL_UINT8(SCREEN_MAP_OVERVIEW, menuListChild(SCREEN_PLAYERS, 0));
  TEST_ASSERT_EQUAL_UINT8((uint8_t)PARAM_VOLUME, menuListChild(SCREEN_PLAYERS, 1));
  TEST_ASSERT_EQUAL_UINT8((uint8_t)PARAM_CV_ENABLE, menuListChild(SCREEN_PLAYERS, 10));

  const MenuScreenDef *effects = menuScreenDef(SCREEN_EFFECTS);
  TEST_ASSERT_EQUAL_UINT8(6, effects->rowCount);
  TEST_ASSERT_EQUAL_UINT8(SCREEN_AUTOPAN, menuListChild(SCREEN_EFFECTS, 5));

  const MenuScreenDef *inputs = menuScreenDef(SCREEN_INPUTS);
  TEST_ASSERT_EQUAL_UINT8(5, inputs->rowCount);
  TEST_ASSERT_EQUAL_UINT8(SCREEN_CV_MODE, menuListChild(SCREEN_INPUTS, 3));

  const MenuScreenDef *cm = menuScreenDef(SCREEN_CONTROL_MAP);
  TEST_ASSERT_EQUAL_UINT8(15, cm->rowCount); // Overview + 14 controls
  TEST_ASSERT_EQUAL_UINT8(SCREEN_MAP_EDIT_BASE, menuListChild(SCREEN_CONTROL_MAP, 1));
  TEST_ASSERT_EQUAL_UINT8(SCREEN_MAP_EDIT_BASE + 13,
                          menuListChild(SCREEN_CONTROL_MAP, 14));
}

static void test_param_pages_are_the_paramids(void) {
  const MenuScreenDef *vol = menuScreenDef((uint8_t)PARAM_VOLUME);
  TEST_ASSERT_TRUE(vol != nullptr);
  TEST_ASSERT_EQUAL_UINT8(SCREEN_KIND_PARAM_PAGE, vol->kind);
  TEST_ASSERT_EQUAL_UINT8((uint8_t)PARAM_VOLUME, vol->paramId);
  const MenuScreenDef *panSpeed = menuScreenDef((uint8_t)PARAM_PAN_SPEED);
  TEST_ASSERT_TRUE(panSpeed != nullptr);
  TEST_ASSERT_EQUAL_UINT8((uint8_t)PARAM_PAN_SPEED, panSpeed->paramId);
  // Structural ids never collide with ParamIds.
  TEST_ASSERT_TRUE(menuScreenDef(SCREEN_ROOT) != nullptr);
  TEST_ASSERT_EQUAL_PTR(nullptr, menuScreenDef(3)); // old LCDML id: dead
}

// ---- contract derivation (the ONE rule) ----

static void test_contracts_per_screen_kind(void) {
  // Players list: ENC1 picks the player, ENC2 navigates.
  menu().open(SCREEN_PLAYERS);
  UiContract c = menu().contract();
  TEST_ASSERT_EQUAL(ENC_ROLE_PLAYER, c.enc0);
  TEST_ASSERT_EQUAL(ENC_ROLE_MENU_NAV, c.enc1);

  // Root list: ENC2 navigates only.
  menu().open(SCREEN_ROOT);
  c = menu().contract();
  TEST_ASSERT_EQUAL(ENC_ROLE_NONE, c.enc0);
  TEST_ASSERT_EQUAL(ENC_ROLE_MENU_NAV, c.enc1);

  // Player parameter page: ENC1 player, ENC2 value.
  menu().open((uint8_t)PARAM_VOLUME);
  c = menu().contract();
  TEST_ASSERT_EQUAL(ENC_ROLE_PLAYER, c.enc0);
  TEST_ASSERT_EQUAL(ENC_ROLE_PAGE_VALUE, c.enc1);

  // Global parameter page: ENC2 value only.
  menu().open((uint8_t)PARAM_REVERB_TIME);
  c = menu().contract();
  TEST_ASSERT_EQUAL(ENC_ROLE_NONE, c.enc0);
  TEST_ASSERT_EQUAL(ENC_ROLE_PAGE_VALUE, c.enc1);

  // Samples browser: ENC1 player, ENC2 scrolls (nav domain).
  menu().open(SCREEN_SAMPLES);
  c = menu().contract();
  TEST_ASSERT_EQUAL(ENC_ROLE_PLAYER, c.enc0);
  TEST_ASSERT_EQUAL(ENC_ROLE_MENU_NAV, c.enc1);

  // Plain action: encoders belong to the action.
  menu().open(SCREEN_MIDI_CHANNEL);
  c = menu().contract();
  TEST_ASSERT_EQUAL(ENC_ROLE_NONE, c.enc0);
  TEST_ASSERT_EQUAL(ENC_ROLE_NONE, c.enc1);
}

static void test_contract_changed_fires_on_transitions(void) {
  menu().open((uint8_t)PARAM_PAN);
  TEST_ASSERT_EQUAL_UINT8((uint8_t)PARAM_PAN, g_log.lastContractScreen);
  TEST_ASSERT_EQUAL(ENC_ROLE_PLAYER, g_log.lastEnc0);
  TEST_ASSERT_EQUAL(ENC_ROLE_PAGE_VALUE, g_log.lastEnc1);
}

// ---- list navigation ----

static void test_enc2_moves_the_cursor_with_wrap(void) {
  menu().open(SCREEN_PLAYERS); // 11 rows
  menu().setCursor(0);
  menu().onEncoderTurn(1, 0); // pin at 0 (delta 0)
  // The reader wraps at 0..127: raw 127 after 0 is a wrap-aware delta of
  // -1 -> the cursor wraps to the last row.
  menu().onEncoderTurn(1, 127);
  TEST_ASSERT_EQUAL_UINT8(10, menu().cursor());
  // raw 1 after 127 is +2 across the wrap (127 -> 0 -> 1).
  menu().onEncoderTurn(1, 1);
  TEST_ASSERT_EQUAL_UINT8(1, menu().cursor());
  menu().onEncoderTurn(1, 3);
  TEST_ASSERT_EQUAL_UINT8(3, menu().cursor());
}

static void test_enc1_picks_the_player_on_player_role_screens(void) {
  menu().open(SCREEN_PLAYERS);
  menu().onEncoderTurn(0, 5);
  TEST_ASSERT_EQUAL_UINT8(1, g_log.playerSelected);
  TEST_ASSERT_EQUAL_INT(5, g_log.lastPlayer);
  // Locked: the pick is blocked (the reader value still tracks).
  ui().lockPlayer();
  g_log.playerSelected = 0;
  menu().onEncoderTurn(0, 6);
  TEST_ASSERT_EQUAL_UINT8(0, g_log.playerSelected);
}

static void test_enter_opens_the_row_child(void) {
  menu().open(SCREEN_ROOT);
  menu().setCursor(0); // Patch
  TEST_ASSERT_TRUE(menu().onPress(1));
  TEST_ASSERT_EQUAL_UINT8(SCREEN_PATCH, menu().current());
  menu().setCursor(0); // Load
  menu().onPress(1);
  TEST_ASSERT_EQUAL_UINT8(SCREEN_PATCH_LOAD, menu().current());
  TEST_ASSERT_TRUE(menu().isAction());
}

static void test_enter_veto_blocks_the_open(void) {
  menu().open(SCREEN_PLAYERS);
  menu().setCursor(1); // Volume page (a row the SD player could lack)
  g_log.vetoResult = true;
  TEST_ASSERT_TRUE(menu().onPress(1));
  TEST_ASSERT_EQUAL_UINT8(1, g_log.listEnterVetoes);
  TEST_ASSERT_EQUAL_UINT8(SCREEN_PLAYERS, menu().current()); // stayed
  g_log.vetoResult = false;
  menu().onPress(1);
  TEST_ASSERT_EQUAL_UINT8((uint8_t)PARAM_VOLUME, menu().current());
}

static void test_back_and_home(void) {
  menu().open(SCREEN_EFFECTS);
  menu().open(SCREEN_REVERB);
  TEST_ASSERT_EQUAL_UINT8(SCREEN_REVERB, menu().current());
  menu().back();
  TEST_ASSERT_EQUAL_UINT8(SCREEN_EFFECTS, menu().current());
  ui().lockPlayer();
  menu().goHome();
  TEST_ASSERT_EQUAL_UINT8(SCREEN_PLAYERS, menu().current());
  TEST_ASSERT_FALSE(ui().isPlayerLocked()); // home unlocks
}

static void test_scroll_window_blocks_and_clamps(void) {
  menu().open(SCREEN_PLAYERS); // 11 rows, 5 visible
  menu().setCursor(0);
  TEST_ASSERT_EQUAL_UINT8(0, menu().firstVisible());
  menu().setCursor(4);
  TEST_ASSERT_EQUAL_UINT8(0, menu().firstVisible());
  menu().setCursor(5);
  TEST_ASSERT_EQUAL_UINT8(5, menu().firstVisible());
  menu().setCursor(10);
  // Clamped so the window fills: last window starts at 11-5 = 6.
  TEST_ASSERT_EQUAL_UINT8(6, menu().firstVisible());
}

// ---- pages ----

static void test_page_value_edits_route_to_the_hook(void) {
  menu().open((uint8_t)PARAM_VOLUME);
  TEST_ASSERT_EQUAL_UINT8((uint8_t)PARAM_VOLUME, menu().activeParamId());
  menu().onEncoderTurn(1, 42);
  TEST_ASSERT_EQUAL_UINT8(1, g_log.pageValueChanged);
  TEST_ASSERT_EQUAL_UINT8((uint8_t)PARAM_VOLUME, g_log.lastPageScreen);
  TEST_ASSERT_EQUAL_INT(42, (int)g_log.lastPageValue);
  // The active page id feeds the control map's page-slider override.
  TEST_ASSERT_EQUAL_UINT8((uint8_t)PARAM_VOLUME, ui().activePageId());
}

static void test_page_enter_closes_and_saves(void) {
  menu().open(SCREEN_PLAYERS);
  menu().setCursor(1);
  menu().onPress(1); // open Volume
  TEST_ASSERT_TRUE(menu().isPage());
  g_log.screenClosed = 0;
  menu().onPress(1); // Enter = confirm + back
  TEST_ASSERT_EQUAL_UINT8(SCREEN_PLAYERS, menu().current());
  TEST_ASSERT_EQUAL_UINT8(1, g_log.screenClosed);
  TEST_ASSERT_EQUAL_UINT8((uint8_t)PARAM_VOLUME, g_log.lastClosed);
  TEST_ASSERT_EQUAL_UINT8(0, ui().activePageId()); // no page open
}

// ---- buttons ----

static void test_enc1_press_toggles_the_lock_only_on_player_screens(void) {
  menu().open(SCREEN_PLAYERS);
  menu().onPress(0);
  TEST_ASSERT_TRUE(ui().isPlayerLocked());
  menu().onPress(0);
  TEST_ASSERT_FALSE(ui().isPlayerLocked());

  menu().open(SCREEN_ROOT); // no player role
  g_log.actionEvents = 0;
  TEST_ASSERT_FALSE(menu().onPress(0)); // not consumed -> map may fire
}

static void test_enc1_long_press_opens_samples_keeping_the_lock(void) {
  menu().open(SCREEN_PLAYERS);
  ui().lockPlayer();
  menu().onLongPress(0);
  TEST_ASSERT_EQUAL_UINT8(SCREEN_SAMPLES, menu().current());
  TEST_ASSERT_TRUE(ui().isPlayerLocked()); // kept
  // No-op when already there.
  menu().onLongPress(0);
  TEST_ASSERT_EQUAL_UINT8(SCREEN_SAMPLES, menu().current());
}

static void test_enc2_long_press_goes_home(void) {
  menu().open(SCREEN_ROOT);
  menu().open(SCREEN_INPUTS);
  menu().open((uint8_t)PARAM_INPUT_GAIN);
  menu().onLongPress(1);
  TEST_ASSERT_EQUAL_UINT8(SCREEN_PLAYERS, menu().current());
}

static void test_enc2_double_press_goes_back(void) {
  menu().open(SCREEN_ROOT);
  menu().open(SCREEN_PATCH);
  g_log.vetoResult = false;
  menu().onDoublePress(1);
  TEST_ASSERT_EQUAL_UINT8(SCREEN_ROOT, menu().current());
}

// ---- action delegation ----

static void test_actions_receive_every_event(void) {
  menu().open(SCREEN_SAMPLES);
  MenuEvent ev;
  ev.type = MENU_EVT_ENCODER;
  ev.encoder = 1;
  ev.value = 3;
  menu().onEncoderTurn(1, 3);
  TEST_ASSERT_EQUAL_UINT8(1, g_log.actionEvents);
  TEST_ASSERT_EQUAL_UINT8(SCREEN_SAMPLES, g_log.lastActionScreen);
  TEST_ASSERT_EQUAL_UINT8(MENU_EVT_ENCODER, g_log.lastActionType);

  menu().onPress(1);
  TEST_ASSERT_EQUAL_UINT8(MENU_EVT_PRESS, g_log.lastActionType);
  menu().onLongPress(0);
  // ENC1 long press is the engine's Samples shortcut — no-op here (already
  // on Samples), so the action saw nothing new.
  TEST_ASSERT_EQUAL_UINT8(SCREEN_SAMPLES, menu().current());
  menu().onDoublePress(1);
  TEST_ASSERT_EQUAL_UINT8(MENU_EVT_DOUBLE_PRESS, g_log.lastActionType);
}

static void test_open_rejects_unknown_screens(void) {
  uint8_t before = menu().current();
  menu().open(99);
  TEST_ASSERT_EQUAL_UINT8(before, menu().current());
  TEST_ASSERT_EQUAL_PTR(nullptr, menuScreenDef(99));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_boots_into_players_with_root_above);
  RUN_TEST(test_screen_table_structure);
  RUN_TEST(test_param_pages_are_the_paramids);
  RUN_TEST(test_contracts_per_screen_kind);
  RUN_TEST(test_contract_changed_fires_on_transitions);
  RUN_TEST(test_enc2_moves_the_cursor_with_wrap);
  RUN_TEST(test_enc1_picks_the_player_on_player_role_screens);
  RUN_TEST(test_enter_opens_the_row_child);
  RUN_TEST(test_enter_veto_blocks_the_open);
  RUN_TEST(test_back_and_home);
  RUN_TEST(test_scroll_window_blocks_and_clamps);
  RUN_TEST(test_page_value_edits_route_to_the_hook);
  RUN_TEST(test_page_enter_closes_and_saves);
  RUN_TEST(test_enc1_press_toggles_the_lock_only_on_player_screens);
  RUN_TEST(test_enc1_long_press_opens_samples_keeping_the_lock);
  RUN_TEST(test_enc2_long_press_goes_home);
  RUN_TEST(test_enc2_double_press_goes_back);
  RUN_TEST(test_actions_receive_every_event);
  RUN_TEST(test_open_rejects_unknown_screens);
  return UNITY_END();
}