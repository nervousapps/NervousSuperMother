// Host tests for the pure UI-context contract (src/UiContext.h).
// The wiring (LCDML callbacks, encoder programming, nav machine) is
// target-only; what is tested here is the ONE derivation of the screen's
// control contract that used to be written out four times.

#include <unity.h>

#include "UiContext.h"
#include "param_wiring_stubs.h"

void setUp(void) {}
void tearDown(void) {}

// The home screen (no menu open) navigates nothing: it has no list.
static void test_home_screen_contract(void) {
  UiContract c = deriveUiContract(false, 0, false);
  TEST_ASSERT_EQUAL(ENC_ROLE_NONE, c.enc0);
  TEST_ASSERT_EQUAL(ENC_ROLE_NONE, c.enc1);
}

static void test_menu_submenu_contract(void) {
  UiContract c = deriveUiContract(true, 0, false);
  TEST_ASSERT_EQUAL(ENC_ROLE_NONE, c.enc0);
  TEST_ASSERT_EQUAL(ENC_ROLE_MENU_NAV, c.enc1);
}

static void test_menu_players_list_contract(void) {
  // Players list (no page open): ENC2 navigates the parameter-page list.
  // ENC1 selects the player on the pages themselves (and in the Samples
  // menu), not on the list.
  UiContract c = deriveUiContract(true, 0, false);
  TEST_ASSERT_EQUAL(ENC_ROLE_NONE, c.enc0);
  TEST_ASSERT_EQUAL(ENC_ROLE_MENU_NAV, c.enc1);
}

static void test_menu_players_param_page_contract(void) {
  // Player parameter page (ids 4-13): ENC1 selects the player, ENC2 edits.
  UiContract c = deriveUiContract(true, 4, true);
  TEST_ASSERT_EQUAL(ENC_ROLE_PLAYER, c.enc0);
  TEST_ASSERT_EQUAL(ENC_ROLE_PAGE_VALUE, c.enc1);
}

static void test_menu_value_page_contract(void) {
  UiContract c = deriveUiContract(true, 16, false);
  TEST_ASSERT_EQUAL(ENC_ROLE_NONE, c.enc0);
  TEST_ASSERT_EQUAL(ENC_ROLE_PAGE_VALUE, c.enc1);
}

static void test_identity_is_owned_by_the_context(void) {
  ui().setInMenu(true);
  ui().setActivePage(4);
  TEST_ASSERT_TRUE(ui().inMenu());
  TEST_ASSERT_EQUAL_UINT8(4, ui().activePageId());

  // A player-scoped page (Volume) gives ENC1=player-select + ENC2=page-value
  TEST_ASSERT_EQUAL(ENC_ROLE_PAGE_VALUE, ui().contract().enc1);

  // A global page (Reverb Time) gives the page-value contract
  ui().setActivePage(16);
  TEST_ASSERT_EQUAL(ENC_ROLE_PAGE_VALUE, ui().contract().enc1);

  // No open page: menu navigation
  ui().setActivePage(0);
  TEST_ASSERT_EQUAL(ENC_ROLE_MENU_NAV, ui().contract().enc1);

  // Back to the home screen: nothing to navigate
  ui().setInMenu(false);
  TEST_ASSERT_EQUAL(ENC_ROLE_NONE, ui().contract().enc0);
  TEST_ASSERT_EQUAL(ENC_ROLE_NONE, ui().contract().enc1);
}

int main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_home_screen_contract);
  RUN_TEST(test_menu_submenu_contract);
  RUN_TEST(test_menu_players_list_contract);
  RUN_TEST(test_menu_players_param_page_contract);
  RUN_TEST(test_menu_value_page_contract);
  RUN_TEST(test_identity_is_owned_by_the_context);
  return UNITY_END();
}