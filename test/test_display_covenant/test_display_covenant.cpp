// Host tests for the pixel display covenant (src/ui/OledCovenant.h) — the
// 128x64 rewrite of the T41 layout covenant. Every T41 concept is kept and
// made executable: the meter owns the right edge (x >= 118), the player box
// owns x 100..117 y 0..9 (spinner / OK tick / X flash steal it in order),
// the scrollbar owns x 0..3 with a bracketed selection cell, the HW overlay
// is the transient footer-right block, and the state machines (OK flash,
// X flash, spinner, overlay window, boot animation) tick on injected time.

#include <unity.h>

#include "OledCovenant.h"
#include "param_wiring_stubs.h" // ParametersFormat.o links into every test

using namespace nsg::ui;

void setUp(void) {}
void tearDown(void) {}

// ---- zone ownership ----

// True when any lit pixel lies outside [x0, x1] (inclusive).
static bool hasPixelOutside(const OledCanvas &c, uint16_t x0, uint16_t x1) {
  for (uint16_t y = 0; y < OledCanvas::kHeight; y++)
    for (uint16_t x = 0; x < OledCanvas::kWidth; x++)
      if (c.getPixel(x, y) && (x < x0 || x > x1))
        return true;
  return false;
}

static void test_meter_owns_the_right_edge_only(void) {
  OledCanvas c;
  drawPeakMeter(c, 50, 100);
  // Every lit pixel is inside the meter zone.
  TEST_ASSERT_FALSE(hasPixelOutside(c, kMeterZoneX, OledCanvas::kWidth - 1));
  // L bar half, R bar full — both bars grow from the bottom.
  TEST_ASSERT_TRUE(c.getPixel(kMeterBarLX, OledCanvas::kHeight - 1));
  TEST_ASSERT_TRUE(c.getPixel(kMeterBarRX, OledCanvas::kHeight - 1));
  // 50% of 64 = 32 px: the L bar's top lit row is 64-32 = 32.
  TEST_ASSERT_TRUE(c.getPixel(kMeterBarLX, 32));
  TEST_ASSERT_FALSE(c.getPixel(kMeterBarLX, 31));
  // 100%: the R bar reaches the top.
  TEST_ASSERT_TRUE(c.getPixel(kMeterBarRX, 0));
  // Nothing above/beside the bars inside the zone is required, but nothing
  // outside it is (checked above).
}

static void test_meter_zero_and_overhundred_clamp(void) {
  OledCanvas c;
  drawPeakMeter(c, 0, 200); // 200 clamps to 100
  // 0%: the L bar is completely empty.
  TEST_ASSERT_FALSE(c.getPixel(kMeterBarLX, 0));
  TEST_ASSERT_FALSE(c.getPixel(kMeterBarLX, OledCanvas::kHeight - 1));
  // 100% (clamped): the R bar reaches the top and the bottom.
  TEST_ASSERT_TRUE(c.getPixel(kMeterBarRX, 0));
  TEST_ASSERT_TRUE(c.getPixel(kMeterBarRX, OledCanvas::kHeight - 1));
}

static void test_scrollbar_owns_x_0_3_and_brackets_selection(void) {
  OledCanvas c;
  drawListScrollbar(c, 2, 11, 1); // cursor row 1
  TEST_ASSERT_FALSE(hasPixelOutside(c, kScrollbarX, kScrollbarX + kScrollbarW - 1));
  // The selected cell (row 1: y 18..25) is bracketed: caps at its top and
  // bottom rows.
  TEST_ASSERT_TRUE(c.getPixel(kScrollbarX + 1, kContentY + 1 * kRowH));
  TEST_ASSERT_TRUE(c.getPixel(kScrollbarX + 1, kContentY + 1 * kRowH + kRowH - 1));
  // The tube runs the whole zone.
  TEST_ASSERT_TRUE(c.getPixel(kScrollbarX + 1, kContentY));
  TEST_ASSERT_TRUE(c.getPixel(kScrollbarX + 2, kContentY + kContentH - 1));
}

static void test_scrollbar_thumb_is_proportional(void) {
  // 11 items, cursor 0 -> thumb at the top; cursor 10 -> thumb at the
  // bottom; the thumb block is within the zone and touches the zone edges.
  OledCanvas top;
  drawListScrollbar(top, 0, 11, -1);
  TEST_ASSERT_TRUE(top.getPixel(kScrollbarX, kContentY));
  TEST_ASSERT_FALSE(top.getPixel(kScrollbarX, kContentY + kContentH - 1));

  OledCanvas bottom;
  drawListScrollbar(bottom, 10, 11, -1);
  TEST_ASSERT_TRUE(bottom.getPixel(kScrollbarX, kContentY + kContentH - 1));
  TEST_ASSERT_FALSE(bottom.getPixel(kScrollbarX, kContentY));
}

static void test_player_number_stays_in_its_box(void) {
  OledCanvas c;
  drawPlayerNumber(c, 2, false);
  TEST_ASSERT_FALSE(hasPixelOutside(c, kPlayerBoxX, kPlayerBoxX + kPlayerBoxW - 1));
  // Locked: the box is filled (inverted number).
  OledCanvas locked;
  drawPlayerNumber(locked, 2, true);
  TEST_ASSERT_TRUE(locked.getPixel(kPlayerBoxX, kPlayerBoxY));
  TEST_ASSERT_TRUE(locked.getPixel(kPlayerBoxX + kPlayerBoxW - 1,
                                   kPlayerBoxY + kPlayerBoxH - 1));
  TEST_ASSERT_FALSE(hasPixelOutside(locked, kPlayerBoxX,
                                    kPlayerBoxX + kPlayerBoxW - 1));
}

static void test_spot_occupants_stay_in_the_player_box(void) {
  OledCanvas c;
  SpinnerState sp;
  spinnerStart(sp, 0);
  for (uint8_t frame = 0; frame < 4; frame++) {
    sp.frame = frame;
    c.clear();
    drawSpinner(c, sp);
    TEST_ASSERT_FALSE_MESSAGE(
        hasPixelOutside(c, kPlayerBoxX, kPlayerBoxX + kPlayerBoxW - 1),
        "spinner frame escaped the player box");
    TEST_ASSERT_TRUE_MESSAGE(c.getPixel(kPlayerBoxX + kPlayerBoxW / 2,
                                        kPlayerBoxY + kPlayerBoxH / 2) ||
                                 frame == 0,
                             "spinner frame drew nothing");
  }
  c.clear();
  drawOkCheck(c);
  TEST_ASSERT_FALSE(hasPixelOutside(c, kPlayerBoxX, kPlayerBoxX + kPlayerBoxW - 1));
  c.clear();
  drawXFlash(c);
  TEST_ASSERT_FALSE(hasPixelOutside(c, kPlayerBoxX, kPlayerBoxX + kPlayerBoxW - 1));
}

static void test_list_rows_stay_in_the_content_zone(void) {
  OledCanvas c;
  drawListRow(c, 4, "SAMPLE START", true); // selected, last row
  // The inverted band + text stay x >= 6 (scrollbar zone) and x <= 117
  // (meter starts at 118), y within 10..49.
  for (uint16_t y = 0; y < OledCanvas::kHeight; y++)
    for (uint16_t x = 0; x < OledCanvas::kWidth; x++)
      if (c.getPixel(x, y)) {
        // The selected band starts 2 px left of the text and spans to the
        // meter edge (x 117).
        TEST_ASSERT_TRUE_MESSAGE(x >= kContentX - 2 && x <= kContentX + kContentW - 1,
                                 "row pixel escaped the content width");
        TEST_ASSERT_TRUE_MESSAGE(y >= kContentY && y < kContentY + kContentH,
                                 "row pixel escaped the content height");
      }
  // Selected rows are inverted: the band is lit where the text is not.
  TEST_ASSERT_TRUE(c.getPixel(kContentX - 2, kContentY + 4 * kRowH));
}

static void test_value_and_pan_bars_stay_in_their_rect(void) {
  OledCanvas c;
  drawValueBar(c, 75, 8, 38, 110, 8);
  for (uint16_t y = 0; y < OledCanvas::kHeight; y++)
    for (uint16_t x = 0; x < OledCanvas::kWidth; x++)
      if (c.getPixel(x, y))
        TEST_ASSERT_TRUE(x >= 8 && x < 118 && y >= 38 && y < 46);

  OledCanvas p;
  drawPanBar(p, 50, 8, 38, 110, 8);
  // Center marker lit at the middle column.
  TEST_ASSERT_TRUE(p.getPixel(8 + 55, 38));
  for (uint16_t y = 0; y < OledCanvas::kHeight; y++)
    for (uint16_t x = 0; x < OledCanvas::kWidth; x++)
      if (p.getPixel(x, y))
        TEST_ASSERT_TRUE(x >= 8 && x < 118 && y >= 38 && y < 46);
}

// ---- state machines (injected time) ----

static void test_ok_flash_flashes_twice_then_stops(void) {
  OkFlashState st;
  okFlashStart(st, 0);
  TEST_ASSERT_TRUE(okFlashVisible(st));
  okFlashTick(st, 149);
  TEST_ASSERT_TRUE(okFlashVisible(st)); // not yet
  okFlashTick(st, 150);
  TEST_ASSERT_FALSE(okFlashVisible(st)); // OFF half-cycle 1
  okFlashTick(st, 300);
  TEST_ASSERT_TRUE(okFlashVisible(st)); // ON half-cycle 2
  okFlashTick(st, 450);
  TEST_ASSERT_FALSE(okFlashVisible(st)); // OFF half-cycle 2 -> done
  TEST_ASSERT_FALSE(okFlashActive(st));
  okFlashTick(st, 10000);
  TEST_ASSERT_FALSE(okFlashActive(st)); // stays stopped
}

static void test_x_flash_flashes_three_times(void) {
  XFlashState st;
  xFlashStart(st, 0);
  TEST_ASSERT_TRUE(xFlashVisible(st)); // ON half-cycle 1
  // Each tick toggles a 200 ms half-cycle: OFF(1) ON(2) OFF(3) ON(4) then
  // the third OFF completes 3 flashes and stops.
  xFlashTick(st, 200);
  TEST_ASSERT_TRUE(xFlashActive(st));
  xFlashTick(st, 400);
  TEST_ASSERT_TRUE(xFlashActive(st));
  xFlashTick(st, 600);
  TEST_ASSERT_TRUE(xFlashActive(st));
  xFlashTick(st, 800);
  TEST_ASSERT_TRUE(xFlashActive(st));
  xFlashTick(st, 1000);
  TEST_ASSERT_FALSE(xFlashActive(st)); // 3 flashes done
  xFlashTick(st, 10000);
  TEST_ASSERT_FALSE(xFlashActive(st)); // stays stopped
}

static void test_spinner_steps_every_100ms(void) {
  SpinnerState st;
  spinnerStart(st, 1000);
  TEST_ASSERT_EQUAL_UINT8(0, st.frame);
  spinnerTick(st, 1099);
  TEST_ASSERT_EQUAL_UINT8(0, st.frame); // 99 ms: not yet
  spinnerTick(st, 1100);
  TEST_ASSERT_EQUAL_UINT8(1, st.frame); // 100 ms since the last step
  spinnerTick(st, 1150);
  TEST_ASSERT_EQUAL_UINT8(1, st.frame); // only 50 ms since then
  spinnerTick(st, 1200);
  TEST_ASSERT_EQUAL_UINT8(2, st.frame);
}

static void test_hw_overlay_window_is_two_seconds(void) {
  HwOverlayState st;
  hwOverlayArm(st, "VOL", "87", 5000);
  TEST_ASSERT_TRUE(hwOverlayVisible(st, 5000));
  TEST_ASSERT_TRUE(hwOverlayVisible(st, 6999));
  TEST_ASSERT_FALSE(hwOverlayVisible(st, 7000)); // lapsed
  // Re-arming restarts the window.
  hwOverlayArm(st, "SPD", "1.0", 8000);
  TEST_ASSERT_TRUE(hwOverlayVisible(st, 9999));
  TEST_ASSERT_FALSE(hwOverlayVisible(st, 10001));
}

static void test_hw_overlay_text_pads_and_trims_to_three_chars(void) {
  char dst[HW_PARAM_OVERLAY_WIDTH + 1];
  hwParamOverlayText(dst, "VOL");
  TEST_ASSERT_EQUAL_STRING("VOL", dst);
  hwParamOverlayText(dst, "P");
  TEST_ASSERT_EQUAL_STRING("P  ", dst);
  hwParamOverlayText(dst, "LOOP");
  TEST_ASSERT_EQUAL_STRING("LOO", dst);
  hwParamOverlayText(dst, nullptr);
  TEST_ASSERT_EQUAL_STRING("   ", dst);
}

static void test_boot_animation_reveals_then_done(void) {
  BootAnimState st;
  bootAnimStart(st, 0);
  TEST_ASSERT_EQUAL_UINT8(0, bootAnimRevealed(st, 0));
  TEST_ASSERT_EQUAL_UINT8(8, bootAnimRevealed(st, BOOT_REVEAL_MS / 2));
  TEST_ASSERT_EQUAL_UINT8((uint8_t)strlen(BOOT_TEXT),
                          bootAnimRevealed(st, BOOT_REVEAL_MS));
  TEST_ASSERT_FALSE(bootAnimDone(st, BOOT_REVEAL_MS + 100));
  TEST_ASSERT_TRUE(bootAnimDone(st, BOOT_TOTAL_MS));
  // Inactive: nothing revealed, immediately done.
  BootAnimState off;
  TEST_ASSERT_EQUAL_UINT8(0, bootAnimRevealed(off, 0));
  TEST_ASSERT_TRUE(bootAnimDone(off, 0));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_meter_owns_the_right_edge_only);
  RUN_TEST(test_meter_zero_and_overhundred_clamp);
  RUN_TEST(test_scrollbar_owns_x_0_3_and_brackets_selection);
  RUN_TEST(test_scrollbar_thumb_is_proportional);
  RUN_TEST(test_player_number_stays_in_its_box);
  RUN_TEST(test_spot_occupants_stay_in_the_player_box);
  RUN_TEST(test_list_rows_stay_in_the_content_zone);
  RUN_TEST(test_value_and_pan_bars_stay_in_their_rect);
  RUN_TEST(test_ok_flash_flashes_twice_then_stops);
  RUN_TEST(test_x_flash_flashes_three_times);
  RUN_TEST(test_spinner_steps_every_100ms);
  RUN_TEST(test_hw_overlay_window_is_two_seconds);
  RUN_TEST(test_hw_overlay_text_pads_and_trims_to_three_chars);
  RUN_TEST(test_boot_animation_reveals_then_done);
  return UNITY_END();
}