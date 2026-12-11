// Host tests for the pure UI-context contract (src/UiContext.h).
// The wiring (LCDML callbacks, encoder programming, nav machine) is
// target-only; what is tested here is the ONE derivation of the screen's
// control contract that used to be written out four times.

#include <unity.h>

#include "UiContext.h"
#include "param_wiring_stubs.h"

void setUp(void) {}
void tearDown(void) {}

static void test_base_screen_contract(void) {
  UiContract c = deriveUiContract(false, 0, false, NAV_PLAYER_SELECT);
  TEST_ASSERT_EQUAL(ENC_ROLE_BASE_LIST, c.enc0);
  TEST_ASSERT_EQUAL(ENC_ROLE_NONE, c.enc1);
}

static void test_bank_and_sample_nav_contract(void) {
  UiContract bank = deriveUiContract(false, 0, false, NAV_BANK_SELECT);
  TEST_ASSERT_EQUAL(ENC_ROLE_PLAYER, bank.enc0);
  TEST_ASSERT_EQUAL(ENC_ROLE_BANK, bank.enc1);

  UiContract sample = deriveUiContract(false, 0, false, NAV_SAMPLE_SELECT);
  TEST_ASSERT_EQUAL(ENC_ROLE_PLAYER, sample.enc0);
  TEST_ASSERT_EQUAL(ENC_ROLE_SAMPLE, sample.enc1);
}

static void test_menu_submenu_contract(void) {
  UiContract c = deriveUiContract(true, 0, false, NAV_PLAYER_SELECT);
  TEST_ASSERT_EQUAL(ENC_ROLE_NONE, c.enc0);
  TEST_ASSERT_EQUAL(ENC_ROLE_MENU_NAV, c.enc1);
}

static void test_menu_players_base_contract(void) {
  // Players base page (id 3): ENC1 selects the player, ENC2 has no role.
  UiContract c = deriveUiContract(true, 0, false, NAV_PLAYER_SELECT, 3);
  TEST_ASSERT_EQUAL(ENC_ROLE_PLAYER, c.enc0);
  TEST_ASSERT_EQUAL(ENC_ROLE_NONE, c.enc1);
}

static void test_menu_players_param_page_contract(void) {
  // Player parameter page (id 4-13): ENC1 selects the player, ENC2 edits.
  UiContract c = deriveUiContract(true, 4, true, NAV_PLAYER_SELECT, 5);
  TEST_ASSERT_EQUAL(ENC_ROLE_PLAYER, c.enc0);
  TEST_ASSERT_EQUAL(ENC_ROLE_PAGE_VALUE, c.enc1);
}

static void test_menu_player_page_contract(void) {
  // functionId defaults to 0 (root page), so activePageId=4 takes the
  // pageHasPlayer branch: ENC1=PLAYER, ENC2=PAGE_VALUE.
  UiContract c = deriveUiContract(true, 4, true, NAV_PLAYER_SELECT);
  TEST_ASSERT_EQUAL(ENC_ROLE_PLAYER, c.enc0);
  TEST_ASSERT_EQUAL(ENC_ROLE_PAGE_VALUE, c.enc1);
}

static void test_menu_value_page_contract(void) {
  UiContract c = deriveUiContract(true, 16, false, NAV_PLAYER_SELECT);
  TEST_ASSERT_EQUAL(ENC_ROLE_NONE, c.enc0);
  TEST_ASSERT_EQUAL(ENC_ROLE_PAGE_VALUE, c.enc1);
}

static void test_identity_is_owned_by_the_context(void) {
  ui().setInMenu(true);
  ui().setActivePage(4);
  ui().setBaseListIndex(3);
  TEST_ASSERT_TRUE(ui().inMenu());
  TEST_ASSERT_EQUAL_UINT8(4, ui().activePageId());
  TEST_ASSERT_EQUAL_UINT8(3, ui().baseListIndex());

  // A player-scoped page (Volume) gives ENC1=player-select + ENC2=page-value
  TEST_ASSERT_EQUAL(ENC_ROLE_PAGE_VALUE, ui().contract().enc1);

  // A global page (Reverb Time) gives the page-value contract
  ui().setActivePage(16);
  TEST_ASSERT_EQUAL(ENC_ROLE_PAGE_VALUE, ui().contract().enc1);

  // No open page: menu navigation
  ui().setActivePage(0);
  TEST_ASSERT_EQUAL(ENC_ROLE_MENU_NAV, ui().contract().enc1);

  // Back to the base screen
  ui().setInMenu(false);
  ui().setNavState(NAV_BANK_SELECT);
  TEST_ASSERT_EQUAL(ENC_ROLE_BANK, ui().contract().enc1);
  ui().setNavState(NAV_PLAYER_SELECT);
  TEST_ASSERT_EQUAL(ENC_ROLE_BASE_LIST, ui().contract().enc0);
  TEST_ASSERT_EQUAL(ENC_ROLE_NONE, ui().contract().enc1);
}

int main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_base_screen_contract);
  RUN_TEST(test_bank_and_sample_nav_contract);
  RUN_TEST(test_menu_submenu_contract);
  RUN_TEST(test_menu_players_base_contract);
  RUN_TEST(test_menu_players_param_page_contract);
  RUN_TEST(test_menu_player_page_contract);
  RUN_TEST(test_menu_value_page_contract);
  RUN_TEST(test_identity_is_owned_by_the_context);
  return UNITY_END();
}
