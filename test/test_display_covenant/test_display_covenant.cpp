// Host tests for the display covenant (src/display_covenant.h).
// The fake LcdWriter records every call, which makes the CONTEXT.md layout
// rules executable: cols 18-19 are only ever the peak meter, CGRAM slots 4-7
// are only ever the meter, the scrollbar only writes col 0, and bars only use
// slots 2-3.

#include <unity.h>

#include <string>
#include <utility>
#include <vector>

#include "display_covenant.h"
#include "param_wiring_stubs.h"

struct FakeLcdWriter : LcdWriter {
  struct Write {
    uint8_t row, col, value;
  };
  struct Def {
    uint8_t slot;
    uint8_t bitmap[8];
  };
  struct Print {
    uint8_t row, col;
    std::string text;
  };
  std::vector<Write> writes;
  std::vector<uint8_t> createdSlots;
  std::vector<Def> defs;
  std::vector<Print> prints;
  int batches = 0;

  void writeChar(uint8_t row, uint8_t col, char c) override {
    writes.push_back({row, col, (uint8_t)c});
  }
  void printAt(uint8_t row, uint8_t col, const char *text) override {
    prints.push_back({row, col, text ? text : ""});
  }
  void createChar(uint8_t slot, const uint8_t bitmap[8]) override {
    (void)bitmap;
    createdSlots.push_back(slot);
    Def def;
    def.slot = slot;
    for (uint8_t row = 0; row < 8; row++)
      def.bitmap[row] = bitmap[row];
    defs.push_back(def);
  }
  void beginCharBatch() override {
    batches++;
  }
  void endCharBatch() override {
    batches--;
  }
};

// The last bitmap defined for a slot (nullptr when the slot was never defined).
static const uint8_t *lastBitmap(const FakeLcdWriter &fake, uint8_t slot) {
  for (size_t i = fake.defs.size(); i > 0; i--)
    if (fake.defs[i - 1].slot == slot)
      return fake.defs[i - 1].bitmap;
  return nullptr;
}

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

// The bracket says WHICH of the two visible lines is selected, which the
// proportional thumb cannot do on its own (odd counts land it on the wrong
// row). The thumb keeps working, and neither may leave the scrollbar's column
// or its two CGRAM slots.
static void test_scrollbar_brackets_the_selected_row(void) {
  FakeLcdWriter fake;
  drawLeftScrollbar(fake, 3, 9, 1); // cursor 3 of 9: row 1 of 2, thumb pixel 5

  TEST_ASSERT_EQUAL_UINT32(2, fake.writes.size());
  TEST_ASSERT_EQUAL_UINT8(1, fake.writes[0].row); // the bracketed cell
  TEST_ASSERT_EQUAL_UINT8(GLYPH_SCROLL_THUMB, fake.writes[0].value);
  TEST_ASSERT_EQUAL_UINT8(0, fake.writes[1].row); // the thumb's own row
  TEST_ASSERT_EQUAL_UINT8(GLYPH_SCROLL_TRACK, fake.writes[1].value);
  for (const auto &w : fake.writes)
    TEST_ASSERT_EQUAL_UINT8(SCROLLBAR_COL, w.col);
  for (uint8_t slot : fake.createdSlots)
    TEST_ASSERT_TRUE(slot == GLYPH_SCROLL_TRACK || slot == GLYPH_SCROLL_THUMB);
  assertNoMeterColumnWrites(fake);

  // the bracket: caps at the top and bottom, the tube between them
  const uint8_t *bracket = lastBitmap(fake, GLYPH_SCROLL_THUMB);
  TEST_ASSERT_NOT_NULL(bracket);
  TEST_ASSERT_EQUAL_UINT8(0x1F, bracket[0]);
  TEST_ASSERT_EQUAL_UINT8(0x1F, bracket[7]);
  for (uint8_t row = 1; row < 7; row++)
    TEST_ASSERT_EQUAL_UINT8(0x11, bracket[row]);
  // the thumb is in the other row here, so it does not show through the bracket
  const uint8_t *thumb = lastBitmap(fake, GLYPH_SCROLL_TRACK);
  TEST_ASSERT_NOT_NULL(thumb);
  TEST_ASSERT_EQUAL_UINT8(0x1F, thumb[5]);
  TEST_ASSERT_EQUAL_UINT8(0x1F, thumb[6]);
  TEST_ASSERT_EQUAL_UINT8(0x11, thumb[1]);
}

// The thumb inside the bracketed cell: the bracket still owns the row, the
// thumb bar shows through it, and the other row stays plain tube.
static void test_scrollbar_bracket_shows_the_thumb_through(void) {
  FakeLcdWriter fake;
  drawLeftScrollbar(fake, 2, 9, 0); // thumb pixel 3 is in row 0 = the bracketed row

  const uint8_t *bracket = lastBitmap(fake, GLYPH_SCROLL_THUMB);
  TEST_ASSERT_NOT_NULL(bracket);
  TEST_ASSERT_EQUAL_UINT8(0x1F, bracket[0]); // the caps
  TEST_ASSERT_EQUAL_UINT8(0x1F, bracket[7]);
  TEST_ASSERT_EQUAL_UINT8(0x1F, bracket[3]); // the thumb bar shows through
  TEST_ASSERT_EQUAL_UINT8(0x1F, bracket[4]);
  TEST_ASSERT_EQUAL_UINT8(0x11, bracket[1]);
  // the other row is plain tube
  const uint8_t *tube = lastBitmap(fake, GLYPH_SCROLL_TRACK);
  TEST_ASSERT_NOT_NULL(tube);
  for (uint8_t row = 0; row < 8; row++)
    TEST_ASSERT_EQUAL_UINT8(0x11, tube[row]);
}

// The bracket follows the selected line: crossing to the other row moves it,
// and an unchanged selection redefines nothing.
static void test_scrollbar_bracket_follows_the_cursor(void) {
  FakeLcdWriter fake;
  drawLeftScrollbar(fake, 2, 9, 0);
  size_t defined = fake.defs.size();
  drawLeftScrollbar(fake, 2, 9, 0); // identical: no CGRAM rewrite
  TEST_ASSERT_EQUAL_UINT32(defined, fake.defs.size());

  drawLeftScrollbar(fake, 3, 9, 1); // the cursor moved to the other row
  TEST_ASSERT_TRUE(fake.defs.size() > defined);
  defined = fake.defs.size();
  drawLeftScrollbar(fake, 3, 9, 1);
  TEST_ASSERT_EQUAL_UINT32(defined, fake.defs.size()); // and it stays put there

  displayCovenantResetCaches();
  drawLeftScrollbar(fake, 3, 9, 1); // a reset forces the glyphs back
  TEST_ASSERT_TRUE(fake.defs.size() > defined);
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

// The overlay answers "what did that knob just change?" on every screen (the
// main menu list is the home screen). Its columns are the last ones still
// free: the meter owns cols 18-19 (both rows) and col 17 row 1 is the player
// number, so the label and the value SHARE cols 14-16 and read as one aligned
// block — label on row 0, value on row 1. Every hardware move re-arms the
// 2s window (HW_PARAM_OVERLAY_MS): the overlay is redrawn on every refresh
// while it is armed, and blanks out once it lapses.
static void test_hardware_param_overlay_uses_the_last_free_columns(void) {
  FakeLcdWriter fake;
  drawHardwareParamOverlay(fake, "REV", "50");

  TEST_ASSERT_EQUAL_UINT32(2, fake.prints.size());
  TEST_ASSERT_EQUAL_UINT8(0, fake.prints[0].row);
  TEST_ASSERT_EQUAL_UINT8(HW_PARAM_LABEL_COL, fake.prints[0].col);
  TEST_ASSERT_EQUAL_STRING("REV", fake.prints[0].text.c_str());
  TEST_ASSERT_EQUAL_UINT8(1, fake.prints[1].row);
  TEST_ASSERT_EQUAL_UINT8(HW_PARAM_VALUE_COL, fake.prints[1].col);
  TEST_ASSERT_EQUAL_STRING("50", fake.prints[1].text.c_str());
  // aligned: both lines start in the same column
  TEST_ASSERT_EQUAL_UINT8(fake.prints[0].col, fake.prints[1].col);
  // neither cell reaches the player number or the meter
  TEST_ASSERT_TRUE(HW_PARAM_LABEL_COL + HW_PARAM_OVERLAY_WIDTH - 1 < METER_COL_L);
  TEST_ASSERT_TRUE(HW_PARAM_VALUE_COL + HW_PARAM_OVERLAY_WIDTH - 1 < PLAYER_NUM_COL);
  // plain text through the writer: no CGRAM slots are spent on the overlay
  TEST_ASSERT_TRUE(fake.createdSlots.empty());
  assertNoMeterColumnWrites(fake);
}

// Parameter labels/values are not all 3 characters: a short value is
// space-padded (no stale glyph behind it) and a long one is cut to 3.
static void test_hardware_param_overlay_pads_and_trims_to_three_chars(void) {
  char cell[4] = {};

  hwParamOverlayText(cell, "REV");
  TEST_ASSERT_EQUAL_STRING("REV", cell);
  hwParamOverlayText(cell, "50");
  TEST_ASSERT_EQUAL_STRING("50 ", cell); // padded, not "5" + stale glyph
  hwParamOverlayText(cell, "ON");
  TEST_ASSERT_EQUAL_STRING("ON ", cell);
  hwParamOverlayText(cell, "REVERB");
  TEST_ASSERT_EQUAL_STRING("REV", cell); // trimmed to the 3 overlay columns
  hwParamOverlayText(cell, nullptr);
  TEST_ASSERT_EQUAL_STRING("   ", cell); // no label at all: still 3 chars
}

// The timeout: 2s without a hardware move and both cells blank out, leaving
// the player number (col 17 row 1) and the meter (cols 18-19) alone.
static void test_hardware_param_overlay_clear_blanks_both_cells(void) {
  TEST_ASSERT_EQUAL_UINT32(2000, HW_PARAM_OVERLAY_MS);

  FakeLcdWriter fake;
  clearHardwareParamOverlay(fake);

  TEST_ASSERT_EQUAL_UINT32(2, fake.prints.size());
  TEST_ASSERT_EQUAL_UINT8(0, fake.prints[0].row);
  TEST_ASSERT_EQUAL_UINT8(HW_PARAM_LABEL_COL, fake.prints[0].col);
  TEST_ASSERT_EQUAL_STRING("   ", fake.prints[0].text.c_str());
  TEST_ASSERT_EQUAL_UINT8(1, fake.prints[1].row);
  TEST_ASSERT_EQUAL_UINT8(HW_PARAM_VALUE_COL, fake.prints[1].col);
  TEST_ASSERT_EQUAL_STRING("   ", fake.prints[1].text.c_str());
  // the blank never reaches the player number or the meter
  TEST_ASSERT_TRUE(HW_PARAM_VALUE_COL + HW_PARAM_OVERLAY_WIDTH - 1 < PLAYER_NUM_COL);
  assertNoMeterColumnWrites(fake);
}

int main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_meter_owns_cols_18_19_and_slots_4_7);
  RUN_TEST(test_meter_redraw_cache);
  RUN_TEST(test_scrollbar_only_writes_col_0_and_slots_0_1);
  RUN_TEST(test_scrollbar_thumb_cache_and_reset);
  RUN_TEST(test_scrollbar_brackets_the_selected_row);
  RUN_TEST(test_scrollbar_bracket_shows_the_thumb_through);
  RUN_TEST(test_scrollbar_bracket_follows_the_cursor);
  RUN_TEST(test_value_bar_uses_slots_2_3_within_bar_width);
  RUN_TEST(test_pan_bar_shares_the_value_bar_covenant);
  RUN_TEST(test_ok_check_glyph_bounds_and_shape);
  RUN_TEST(test_ok_flash_flashes_twice_then_stops);
  RUN_TEST(test_hardware_param_overlay_uses_the_last_free_columns);
  RUN_TEST(test_hardware_param_overlay_pads_and_trims_to_three_chars);
  RUN_TEST(test_hardware_param_overlay_clear_blanks_both_cells);
  return UNITY_END();
}
