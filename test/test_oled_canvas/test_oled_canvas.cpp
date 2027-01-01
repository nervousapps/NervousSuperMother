// Host tests for the pure OLED canvas (src/ui/OledCanvas.h).
// The framebuffer uses the SSD1306 GDRAM layout (page-major, bit y%8), so
// the target blit is a memcpy; these tests pin the primitive geometry and
// the font data convention (data[(ch-32)*height + row], bit width-1-col).

#include <unity.h>

#include "OledCanvas.h"
#include "param_wiring_stubs.h" // ParametersFormat.o links into every test

using namespace nsg::ui;

void setUp(void) {}
void tearDown(void) {}

// A synthetic 3x5 font covering ASCII 32..67 (the glyphs the tests use).
// Bit convention = libDaisy's WriteChar rule: (rowBits << col) & 0x8000,
// i.e. column 0 is bit 15 of the word (col 1 = bit 14, col 2 = bit 13).
// Note: libDaisy's FontDef has a const FontWidth member, so font instances
// are aggregate-initialized, never assigned.
static const uint16_t kFont3x5[36 * 5] = {
    // 32 ' '
    0, 0, 0, 0, 0,
    // 33..64: blank (filler so 'A'/'B'/'C' land at the right offsets)
    0, 0, 0, 0, 0, // 33 '!'
    0, 0, 0, 0, 0, // 34
    0, 0, 0, 0, 0, // 35
    0, 0, 0, 0, 0, // 36
    0, 0, 0, 0, 0, // 37
    0, 0, 0, 0, 0, // 38
    0, 0, 0, 0, 0, // 39
    0, 0, 0, 0, 0, // 40
    0, 0, 0, 0, 0, // 41
    0, 0, 0, 0, 0, // 42
    0, 0, 0, 0, 0, // 43
    0, 0, 0, 0, 0, // 44
    0, 0, 0, 0, 0, // 45
    0, 0, 0, 0, 0, // 46
    0, 0, 0, 0, 0, // 47
    0, 0, 0, 0, 0, // 48 '0'
    0, 0, 0, 0, 0, // 49
    0, 0, 0, 0, 0, // 50
    0, 0, 0, 0, 0, // 51
    0, 0, 0, 0, 0, // 52
    0, 0, 0, 0, 0, // 53
    0, 0, 0, 0, 0, // 54
    0, 0, 0, 0, 0, // 55
    0, 0, 0, 0, 0, // 56
    0, 0, 0, 0, 0, // 57
    0, 0, 0, 0, 0, // 58
    0, 0, 0, 0, 0, // 59
    0, 0, 0, 0, 0, // 60
    0, 0, 0, 0, 0, // 61
    0, 0, 0, 0, 0, // 62
    0, 0, 0, 0, 0, // 63
    0, 0, 0, 0, 0, // 64 '@'
    // 65 'A':  .X. / X.X / XXX / X.X / X.X
    0x4000, 0xA000, 0xC000, 0xA000, 0xA000,
    // 66 'B':  XX. / X.X / XX. / X.X / XX.
    0xC000, 0xA000, 0xC000, 0xA000, 0xC000,
    // 67 'C':  .XX / X.. / X.. / X.. / .XX
    0x6000, 0x8000, 0x8000, 0x8000, 0x6000,
};

static FontDef makeFont3x5() {
  const FontDef f = {3, 5, kFont3x5};
  return f;
}

// 'A' rows: 0x4000 (col1) / 0xA000 (cols 0,2) / 0xC000 (cols 0,1,2) / ...

// ---- primitives ----

static void test_clear_and_fill(void) {
  OledCanvas c;
  c.fill(true);
  for (int y = 0; y < 64; y += 7)
    for (int x = 0; x < 128; x += 11)
      TEST_ASSERT_TRUE(c.getPixel((uint16_t)x, (uint16_t)y));
  c.clear();
  TEST_ASSERT_FALSE(c.getPixel(0, 0));
  TEST_ASSERT_FALSE(c.getPixel(127, 63));
}

static void test_pixel_roundtrip_and_clipping(void) {
  OledCanvas c;
  c.setPixel(10, 20, true);
  TEST_ASSERT_TRUE(c.getPixel(10, 20));
  TEST_ASSERT_FALSE(c.getPixel(10, 21));
  c.setPixel(10, 20, false);
  TEST_ASSERT_FALSE(c.getPixel(10, 20));
  // Out-of-range writes/reads are no-ops / false.
  c.setPixel(200, 200, true);
  TEST_ASSERT_FALSE(c.getPixel(200, 200));
  TEST_ASSERT_FALSE(c.getPixel(128, 0));
}

static void test_ssd1306_buffer_layout(void) {
  // The buffer must match the SSD1306 GDRAM layout so the target blit is a
  // memcpy: byte = buf[x + (y/8)*128], bit (y%8).
  OledCanvas c;
  c.setPixel(3, 9, true); // page 1 (y 8..15), bit 1
  TEST_ASSERT_EQUAL_UINT8(0x02, c.buffer()[3 + 1 * 128]);
  c.setPixel(3, 8, true); // page 1, bit 0
  TEST_ASSERT_EQUAL_UINT8(0x03, c.buffer()[3 + 128]);
  c.setPixel(200, 9, true); // clipped: nothing more written
  TEST_ASSERT_EQUAL_UINT8(0x03, c.buffer()[3 + 128]);
}

static void test_lines_and_rects(void) {
  OledCanvas c;
  c.hline(4, 5, 6, true);
  TEST_ASSERT_TRUE(c.getPixel(4, 5));
  TEST_ASSERT_TRUE(c.getPixel(9, 5));
  TEST_ASSERT_FALSE(c.getPixel(10, 5));
  TEST_ASSERT_FALSE(c.getPixel(4, 6));

  c.vline(7, 2, 4, true);
  TEST_ASSERT_TRUE(c.getPixel(7, 2));
  TEST_ASSERT_TRUE(c.getPixel(7, 5));
  TEST_ASSERT_FALSE(c.getPixel(7, 6));

  c.rect(0, 0, 4, 4, true);
  TEST_ASSERT_TRUE(c.getPixel(0, 0));
  TEST_ASSERT_TRUE(c.getPixel(3, 3));
  TEST_ASSERT_FALSE(c.getPixel(1, 1)); // hollow

  c.fillRect(10, 10, 3, 2, true);
  TEST_ASSERT_TRUE(c.getPixel(10, 10));
  TEST_ASSERT_TRUE(c.getPixel(12, 11));
  TEST_ASSERT_FALSE(c.getPixel(13, 10));

  c.invertRect(10, 10, 3, 2);
  TEST_ASSERT_FALSE(c.getPixel(10, 10)); // was on -> now off
  TEST_ASSERT_FALSE(c.getPixel(12, 11));
  // invertRect on empty space lights it up; again empties it.
  c.invertRect(20, 20, 3, 2);
  TEST_ASSERT_TRUE(c.getPixel(20, 20));
  TEST_ASSERT_TRUE(c.getPixel(22, 21));
  c.invertRect(20, 20, 3, 2);
  TEST_ASSERT_FALSE(c.getPixel(20, 20));
}

// ---- text ----

static void test_text_width_and_placement(void) {
  FontDef f = makeFont3x5();
  TEST_ASSERT_EQUAL_UINT16(9, OledCanvas::textWidth(f, "ABC")); // 3 x 3 px
  TEST_ASSERT_EQUAL_UINT16(0, OledCanvas::textWidth(f, ""));

  OledCanvas c;
  OledCanvas::text(c, 0, 0, f, "A");
  // 'A' row0 = 0b010: only the middle column (x 1) lights.
  TEST_ASSERT_TRUE(c.getPixel(1, 0));
  TEST_ASSERT_FALSE(c.getPixel(0, 0));
  TEST_ASSERT_FALSE(c.getPixel(2, 0));
  TEST_ASSERT_TRUE(c.getPixel(0, 2)); // row2 = 0b111
  TEST_ASSERT_FALSE(c.getPixel(0, 5)); // height 5: rows 0..4 only
}

static void test_text_advances_and_spaces(void) {
  FontDef f = makeFont3x5();
  OledCanvas c;
  uint16_t pen = OledCanvas::drawText(c, 0, 0, f, "A B", true);
  TEST_ASSERT_EQUAL_UINT16(9, pen); // 3 chars x 3 px
  // 'A' at x 0..2, space at x 3..5 (blank), 'B' at x 6..8.
  TEST_ASSERT_FALSE(c.getPixel(3, 0));
  TEST_ASSERT_FALSE(c.getPixel(4, 1));
  // 'B' row0 = 0b110: columns 0,1 (x 6,7) light, column 2 (x 8) not.
  TEST_ASSERT_TRUE(c.getPixel(6, 0));
  TEST_ASSERT_TRUE(c.getPixel(7, 0));
  TEST_ASSERT_FALSE(c.getPixel(8, 0));
  // 'B' row1 = 0b101: columns 0,2 (x 6, x 8).
  TEST_ASSERT_TRUE(c.getPixel(6, 1));
  TEST_ASSERT_FALSE(c.getPixel(7, 1));
  TEST_ASSERT_TRUE(c.getPixel(8, 1));
}

static void test_text_clips_at_canvas_edge(void) {
  FontDef f = makeFont3x5();
  OledCanvas c;
  // 'A' at x=126, y=60: row0 lights x 127 only; rows past y 63 and
  // columns past x 127 are clipped — no crash, no out-of-bounds write.
  OledCanvas::text(c, 126, 60, f, "A");
  TEST_ASSERT_TRUE(c.getPixel(127, 60)); // row0 middle column
  TEST_ASSERT_FALSE(c.getPixel(126, 60));
  TEST_ASSERT_TRUE(c.getPixel(126, 62)); // row2 = 0b111 -> x 126, 127
  TEST_ASSERT_TRUE(c.getPixel(127, 62));
}

static void test_text_right_and_center(void) {
  FontDef f = makeFont3x5();
  OledCanvas c;
  uint16_t x = OledCanvas::textRight(c, 10, 0, f, "AB", true);
  TEST_ASSERT_EQUAL_UINT16(5, x); // 10 - 6 + 1
  // 'A' at x 5: row0 middle column -> x 6.
  TEST_ASSERT_TRUE(c.getPixel(6, 0));
  TEST_ASSERT_FALSE(c.getPixel(5, 0));

  OledCanvas c2;
  OledCanvas::textCenter(c2, 0, 0, 10, f, "A", true);
  // width 10, text 3 -> sx = 0 + (10-3)/2 = 3; row0 middle -> x 4.
  TEST_ASSERT_TRUE(c2.getPixel(4, 0));
  TEST_ASSERT_FALSE(c2.getPixel(3, 0));
}

static void test_inverted_text_drawing(void) {
  FontDef f = makeFont3x5();
  OledCanvas c;
  c.fillRect(0, 0, 9, 5, true); // lit band
  OledCanvas::drawText(c, 0, 0, f, "A", false); // dark glyph on it
  TEST_ASSERT_FALSE(c.getPixel(1, 0)); // 'A' row0 middle -> now off
  TEST_ASSERT_TRUE(c.getPixel(0, 0));  // band stays lit around the glyph
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_clear_and_fill);
  RUN_TEST(test_pixel_roundtrip_and_clipping);
  RUN_TEST(test_ssd1306_buffer_layout);
  RUN_TEST(test_lines_and_rects);
  RUN_TEST(test_text_width_and_placement);
  RUN_TEST(test_text_advances_and_spaces);
  RUN_TEST(test_text_clips_at_canvas_edge);
  RUN_TEST(test_text_right_and_center);
  RUN_TEST(test_inverted_text_drawing);
  return UNITY_END();
}