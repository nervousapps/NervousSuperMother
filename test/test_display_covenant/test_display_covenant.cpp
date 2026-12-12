// Host tests for the display covenant (src/display_covenant.h).
// The fake LcdWriter records every call, which makes the CONTEXT.md layout
// rules executable: cols 18-19 are only ever the peak meter, CGRAM slots 4-7
// are only ever the meter, the scrollbar only writes col 0, bars only use
// slots 2-3, and the idle player number only writes col 17.

#include <unity.h>

#include <utility>
#include <vector>

#include "display_covenant.h"
#include "param_wiring_stubs.h"

struct FakeLcdWriter : LcdWriter {
  struct Write {
    uint8_t row, col, value;
  };
  std::vector<Write> writes;
  std::vector<uint8_t> createdSlots;
  std::vector<std::pair<uint8_t, uint8_t>> prints;
  int batches = 0;

  void writeChar(uint8_t row, uint8_t col, char c) override {
    writes.push_back({row, col, (uint8_t)c});
  }
  void printAt(uint8_t row, uint8_t col, const char *text) override {
    (void)text;
    prints.push_back({row, col});
  }
  void createChar(uint8_t slot, const uint8_t bitmap[8]) override {
    (void)bitmap;
    createdSlots.push_back(slot);
  }
  void beginCharBatch() override {
    batches++;
  }
  void endCharBatch() override {
    batches--;
  }
};

void setUp(void) {
  displayCovenantResetCaches();
}
void tearDown(void) {}

static void assertOnlyMeterColumns(const FakeLcdWriter &fake) {
  for (const auto &w : fake.writes) {
    TEST_ASSERT_TRUE_MESSAGE(w.col == METER_COL_L || w.col == METER_COL_R,
                             "non-meter write in the meter columns");
  }
}

// The covenant: nothing but the meter may ever write cols 18-19.
static void assertNoMeterColumnWrites(const FakeLcdWriter &fake) {
  for (const auto &w : fake.writes) {
    TEST_ASSERT_TRUE_MESSAGE(w.col != METER_COL_L && w.col != METER_COL_R,
                             "widget wrote into the peak meter columns");
  }
}

static void test_meter_owns_cols_18_19_and_slots_4_7(void) {
  FakeLcdWriter fake;
  drawDualPeakMeter(fake, 50, 25);

  TEST_ASSERT_EQUAL_UINT32(4, fake.writes.size());
  assertOnlyMeterColumns(fake);
  TEST_ASSERT_EQUAL_UINT32(4, fake.createdSlots.size());
  for (uint8_t slot : fake.createdSlots)
    TEST_ASSERT_TRUE(slot >= GLYPH_METER_L_TOP && slot <= GLYPH_METER_R_BOTTOM);
  TEST_ASSERT_EQUAL_INT(0, fake.batches); // the 4 glyphs were written in one batch
}

static void test_meter_redraw_cache(void) {
  FakeLcdWriter fake;
  drawDualPeakMeter(fake, 60, 60);
  size_t created = fake.createdSlots.size();
  drawDualPeakMeter(fake, 60, 60); // same levels: no CGRAM rewrite
  TEST_ASSERT_EQUAL_UINT32(created, fake.createdSlots.size());
  drawDualPeakMeter(fake, 70, 60); // pixel count changed: 4 glyphs again
  TEST_ASSERT_EQUAL_UINT32(created + 4, fake.createdSlots.size());
}

static void test_scrollbar_only_writes_col_0_and_slots_0_1(void) {
  FakeLcdWriter fake;
  drawLeftScrollbar(fake, 3, 24);
  for (const auto &w : fake.writes)
    TEST_ASSERT_EQUAL_UINT8(SCROLLBAR_COL, w.col);
  for (uint8_t slot : fake.createdSlots)
    TEST_ASSERT_TRUE(slot == GLYPH_SCROLL_TRACK || slot == GLYPH_SCROLL_THUMB);
  // and it never touches the meter columns
  assertNoMeterColumnWrites(fake);
}

static void test_scrollbar_thumb_cache_and_reset(void) {
  FakeLcdWriter fake;
  drawLeftScrollbar(fake, 0, 9);
  size_t created = fake.createdSlots.size();
  drawLeftScrollbar(fake, 0, 9); // identical: no CGRAM rewrite
  TEST_ASSERT_EQUAL_UINT32(created, fake.createdSlots.size());

  displayCovenantResetCaches();
  drawLeftScrollbar(fake, 0, 9); // after a reset the track is redefined
  TEST_ASSERT_TRUE(fake.createdSlots.size() > created);
}

static void test_value_bar_uses_slots_2_3_within_bar_width(void) {
  FakeLcdWriter fake;
  drawValueBar(fake, 50, 14);
  for (uint8_t slot : fake.createdSlots)
    TEST_ASSERT_TRUE(slot == GLYPH_BAR_TRACK || slot == GLYPH_BAR_THUMB);
  for (const auto &w : fake.writes) {
    TEST_ASSERT_EQUAL_UINT8(1, w.row);
    TEST_ASSERT_TRUE(w.col < 14);
  }
  assertNoMeterColumnWrites(fake);
}

static void test_pan_bar_shares_the_value_bar_covenant(void) {
  FakeLcdWriter fake;
  drawPanBar(fake, 50, 14);
  for (uint8_t slot : fake.createdSlots)
    TEST_ASSERT_TRUE(slot == GLYPH_BAR_TRACK || slot == GLYPH_BAR_THUMB);
  assertNoMeterColumnWrites(fake);
}

static void test_idle_player_number(void) {
  FakeLcdWriter unlocked;
  drawIdlePlayerNumber(unlocked, 2, false);
  TEST_ASSERT_EQUAL_UINT32(1, unlocked.writes.size());
  TEST_ASSERT_EQUAL_UINT8(PLAYER_NUM_COL, unlocked.writes[0].col);
  TEST_ASSERT_EQUAL_UINT8('3', unlocked.writes[0].value);
  TEST_ASSERT_TRUE(unlocked.createdSlots.empty());

  FakeLcdWriter locked;
  drawIdlePlayerNumber(locked, 2, true);
  // locked: slot 2 (shared with the menu bars) is redefined, col 17 written
  TEST_ASSERT_EQUAL_UINT32(1, locked.createdSlots.size());
  TEST_ASSERT_EQUAL_UINT8(GLYPH_BAR_TRACK, locked.createdSlots[0]);
  TEST_ASSERT_EQUAL_UINT8(PLAYER_NUM_COL, locked.writes[0].col);
  TEST_ASSERT_EQUAL_UINT8(GLYPH_BAR_TRACK, locked.writes[0].value);
}

// The OK tick must stay inside the 5 display columns and must light pixels
// (a blank glyph is not a tick).
static void test_ok_check_glyph_bounds_and_shape(void) {
  uint8_t lit = 0;
  for (uint8_t row = 0; row < 8; row++) {
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, OK_CHECK_GLYPH[row] & 0xE0,
                                    "glyph pixel outside the 5 columns");
    for (uint8_t bit = 0; bit < 5; bit++)
      if (OK_CHECK_GLYPH[row] & (1 << bit))
        lit++;
  }
  TEST_ASSERT_TRUE_MESSAGE(lit >= 8, "glyph too sparse to read as a tick");
  // the bottom row and the top row are padding: the tick leans, it fills
  TEST_ASSERT_EQUAL_UINT8(0, OK_CHECK_GLYPH[0]);
  TEST_ASSERT_EQUAL_UINT8(0, OK_CHECK_GLYPH[7]);
}

// The flash: ON, OFF, ON, OFF — then the player number takes the spot back.
static void test_ok_flash_flashes_twice_then_stops(void) {
  OkFlashState st;
  TEST_ASSERT_FALSE(okFlashActive(st));
  TEST_ASSERT_FALSE(okFlashVisible(st));

  okFlashStart(st, 1000);
  TEST_ASSERT_TRUE(okFlashActive(st));
  TEST_ASSERT_TRUE(okFlashVisible(st)); // first flash starts ON

  // ON held for the whole half-cycle
  okFlashTick(st, 1000 + OK_FLASH_HALF_MS - 1);
  TEST_ASSERT_TRUE(okFlashVisible(st));

  // first flash OFF: spot blanked, flash still owns it
  okFlashTick(st, 1000 + OK_FLASH_HALF_MS);
  TEST_ASSERT_TRUE(okFlashActive(st));
  TEST_ASSERT_FALSE(okFlashVisible(st));
  okFlashTick(st, 1000 + 2 * OK_FLASH_HALF_MS - 1);
  TEST_ASSERT_FALSE(okFlashVisible(st));

  // second flash ON, then OFF: finished
  okFlashTick(st, 1000 + 2 * OK_FLASH_HALF_MS);
  TEST_ASSERT_TRUE(okFlashVisible(st));
  okFlashTick(st, 1000 + 3 * OK_FLASH_HALF_MS);
  TEST_ASSERT_FALSE(okFlashVisible(st));
  TEST_ASSERT_FALSE(okFlashActive(st));

  // a finished flash stays finished
  okFlashTick(st, 1000 + 10 * OK_FLASH_HALF_MS);
  TEST_ASSERT_FALSE(okFlashActive(st));

  // stop() releases the spot immediately
  okFlashStart(st, 2000);
  okFlashStop(st);
  TEST_ASSERT_FALSE(okFlashActive(st));
}

static void test_ok_tick_draws_at_the_player_number_spot(void) {
  FakeLcdWriter fake;
  drawIdleOkTick(fake);
  TEST_ASSERT_EQUAL_UINT32(1, fake.writes.size());
  TEST_ASSERT_EQUAL_UINT8(1, fake.writes[0].row);
  TEST_ASSERT_EQUAL_UINT8(PLAYER_NUM_COL, fake.writes[0].col);
  // slot 2: shared with the inverted player number and the menu bars
  TEST_ASSERT_EQUAL_UINT32(1, fake.createdSlots.size());
  TEST_ASSERT_EQUAL_UINT8(GLYPH_BAR_TRACK, fake.createdSlots[0]);
  TEST_ASSERT_EQUAL_UINT8(GLYPH_BAR_TRACK, fake.writes[0].value);
  assertNoMeterColumnWrites(fake);

  FakeLcdWriter blank;
  clearIdlePlayerNumber(blank);
  TEST_ASSERT_EQUAL_UINT32(1, blank.writes.size());
  TEST_ASSERT_EQUAL_UINT8(PLAYER_NUM_COL, blank.writes[0].col);
  TEST_ASSERT_EQUAL_UINT8(' ', blank.writes[0].value);
}

int main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_meter_owns_cols_18_19_and_slots_4_7);
  RUN_TEST(test_meter_redraw_cache);
  RUN_TEST(test_scrollbar_only_writes_col_0_and_slots_0_1);
  RUN_TEST(test_scrollbar_thumb_cache_and_reset);
  RUN_TEST(test_value_bar_uses_slots_2_3_within_bar_width);
  RUN_TEST(test_pan_bar_shares_the_value_bar_covenant);
  RUN_TEST(test_idle_player_number);
  RUN_TEST(test_ok_check_glyph_bounds_and_shape);
  RUN_TEST(test_ok_flash_flashes_twice_then_stops);
  RUN_TEST(test_ok_tick_draws_at_the_player_number_spot);
  return UNITY_END();
}
