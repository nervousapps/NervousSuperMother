#ifndef DISPLAY_COVENANT_H
#define DISPLAY_COVENANT_H

// ============================================================
// DISPLAY COVENANT — the CONTEXT.md layout rules, in code.
//
//   columns 18-19 : the dual peak meter, always (idle and menus), CGRAM 4-7
//   column 0      : the left scrollbar (lists), CGRAM 0-1
//   slots 2-3     : value/pan bars; slot 2 is SHARED with the idle inverted
//                   player number, which is redefined on every idle redraw
//   column 17 row 1 : player number (idle); the clip-load spinner steals it
//                   during a load, and the "sample loaded" OK tick flashes
//                   there twice after a load completes
//
// All drawing goes through LcdWriter (the display output seam). This header is
// pure: no Arduino/LiquidCrystal includes, so the covenant is host-testable.
// ============================================================

#include <display/LcdWriter.h>
#include <stdint.h>
#include <string.h>

// ---- covenant constants ----
static const uint8_t LCD_COLUMNS = 20;
static const uint8_t TEXT_MAX_COL = 17;   // cols 0-17 are text/widgets
static const uint8_t METER_COL_L = 18;    // meter: left channel, rows 0/1
static const uint8_t METER_COL_R = 19;    // meter: right channel, rows 0/1
static const uint8_t PLAYER_NUM_COL = 17; // row 1 (idle); spinner steals it
static const uint8_t SCROLLBAR_COL = 0;

// CGRAM slot ownership (HD44780: 8 slots)
enum GlyphSlot : uint8_t {
  GLYPH_SCROLL_TRACK = 0,
  GLYPH_SCROLL_THUMB = 1,
  // Shared: menu value/pan bars AND the idle inverted player number. The
  // player number is redefined on every idle redraw, the bars redefine the
  // track on every draw — that regeneration is the sharing policy.
  GLYPH_BAR_TRACK = 2,
  GLYPH_BAR_THUMB = 3,
  GLYPH_METER_L_TOP = 4,
  GLYPH_METER_L_BOTTOM = 5,
  GLYPH_METER_R_TOP = 6,
  GLYPH_METER_R_BOTTOM = 7,
};

// Inverted player numbers 1-8 (bitmaps, 5-bit rows)
static const uint8_t inverted_numbers[8][8] = {
  {0x1F, 0x1B, 0x13, 0x1B, 0x1B, 0x1B, 0x1B, 0x1F},
  {0x1F, 0x1B, 0x15, 0x1D, 0x1B, 0x17, 0x11, 0x1F},
  {0x1F, 0x11, 0x1D, 0x1B, 0x1D, 0x15, 0x1B, 0x1F},
  {0x1F, 0x17, 0x17, 0x15, 0x11, 0x1D, 0x1D, 0x1F},
  {0x1F, 0x11, 0x17, 0x13, 0x1D, 0x1D, 0x13, 0x1F},
  {0x1F, 0x19, 0x17, 0x13, 0x15, 0x15, 0x1B, 0x1F},
  {0x1F, 0x11, 0x1D, 0x1D, 0x1D, 0x1D, 0x1D, 0x1F},
  {0x1F, 0x1B, 0x15, 0x15, 0x1B, 0x15, 0x15, 0x1F},
};

// Test/mode-switch hook: forget the redraw caches (glyphs are redefined on
// the next draw anyway, this only forces the writes).
inline bool &displayCovenantResetFlag() {
  static bool flag = false;
  return flag;
}
inline void displayCovenantResetCaches() {
  displayCovenantResetFlag() = true;
}

// ---- left scrollbar: col 0, slots 0-1 ----
// count <= 0 only resets the thumb cache (no LCD writes) for non-list modes.
inline void drawLeftScrollbar(LcdWriter &out, int index, int count) {
  static const uint8_t track[8] = {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11};
  static bool trackLoaded = false;
  static int8_t lastThumbPixel = -1;
  static bool lastLargeList = false;

  if (count <= 0) {
    lastThumbPixel = -1;
    lastLargeList = false;
    return;
  }

  if (displayCovenantResetFlag()) {
    trackLoaded = false;
    lastThumbPixel = -1;
    displayCovenantResetFlag() = false;
  }

  if (!trackLoaded) {
    out.createChar(GLYPH_SCROLL_TRACK, track);
    trackLoaded = true;
  }

  // Thumb position in pixels: 0-15 across 2 rows x 8 pixels
  uint8_t thumbPixel = (count <= 1) ? 0 : (uint8_t)((15 * index) / (count - 1));
  bool largeList = count > 20;

  // Rebuild the thumb glyph only when position or style changed (CGRAM flicker)
  if (thumbPixel != (uint8_t)lastThumbPixel || largeList != lastLargeList) {
    lastThumbPixel = (int8_t)thumbPixel;
    lastLargeList = largeList;
    uint8_t thumbChar[8];
    uint8_t barRow = thumbPixel % 8;
    if (largeList) {
      for (uint8_t row = 0; row < 8; row++)
        thumbChar[row] = (row == barRow) ? 0x1F : 0x11;
    } else {
      if (barRow > 6)
        barRow = 6;
      for (uint8_t row = 0; row < 8; row++)
        thumbChar[row] = (row == barRow || row == barRow + 1) ? 0x1F : 0x11;
    }
    out.createChar(GLYPH_SCROLL_THUMB, thumbChar);
  }

  out.writeChar(0, SCROLLBAR_COL, (char)GLYPH_SCROLL_TRACK);
  out.writeChar(1, SCROLLBAR_COL, (char)GLYPH_SCROLL_TRACK);
  out.writeChar(thumbPixel / 8, SCROLLBAR_COL, (char)GLYPH_SCROLL_THUMB);
}

// ---- dual peak meter: cols 18-19 only, slots 4-7 only ----
inline void drawDualPeakMeter(LcdWriter &out, uint8_t leftPercent, uint8_t rightPercent) {
  if (leftPercent > 100)
    leftPercent = 100;
  if (rightPercent > 100)
    rightPercent = 100;

  // Map 0-100% to 0-16 filled pixels (2 rows x 8 pixels), filled bottom-to-top.
  uint8_t leftFilledPixels = (leftPercent * 16 + 50) / 100;
  uint8_t rightFilledPixels = (rightPercent * 16 + 50) / 100;

  // Cache: only rewrite CGRAM when filled pixel counts change.
  // Each createChar takes ~300us; 4 chars = ~1200us of LCD busy time per frame.
  static uint8_t lastLeftFilledPixels = 255;
  static uint8_t lastRightFilledPixels = 255;
  if (leftFilledPixels != lastLeftFilledPixels || rightFilledPixels != lastRightFilledPixels) {
    lastLeftFilledPixels = leftFilledPixels;
    lastRightFilledPixels = rightFilledPixels;
    uint8_t leftTopFill = leftFilledPixels > 8 ? leftFilledPixels - 8 : 0;
    uint8_t leftBottomFill = leftFilledPixels > 8 ? 8 : leftFilledPixels;
    uint8_t rightTopFill = rightFilledPixels > 8 ? rightFilledPixels - 8 : 0;
    uint8_t rightBottomFill = rightFilledPixels > 8 ? 8 : rightFilledPixels;

    uint8_t leftTopGlyph[8] = {};
    uint8_t leftBottomGlyph[8] = {};
    uint8_t rightTopGlyph[8] = {};
    uint8_t rightBottomGlyph[8] = {};

    for (uint8_t pixel = 0; pixel < leftTopFill; pixel++)
      leftTopGlyph[7 - pixel] = 0x1F;
    for (uint8_t pixel = 0; pixel < leftBottomFill; pixel++)
      leftBottomGlyph[7 - pixel] = 0x1F;
    for (uint8_t pixel = 0; pixel < rightTopFill; pixel++)
      rightTopGlyph[7 - pixel] = 0x1F;
    for (uint8_t pixel = 0; pixel < rightBottomFill; pixel++)
      rightBottomGlyph[7 - pixel] = 0x1F;

    out.beginCharBatch();
    out.createChar(GLYPH_METER_L_TOP, leftTopGlyph);
    out.createChar(GLYPH_METER_L_BOTTOM, leftBottomGlyph);
    out.createChar(GLYPH_METER_R_TOP, rightTopGlyph);
    out.createChar(GLYPH_METER_R_BOTTOM, rightBottomGlyph);
    out.endCharBatch();
  }

  // Right end of the LCD: row 0 = top, row 1 = bottom
  out.writeChar(0, METER_COL_L, (char)GLYPH_METER_L_TOP);
  out.writeChar(1, METER_COL_L, (char)GLYPH_METER_L_BOTTOM);
  out.writeChar(0, METER_COL_R, (char)GLYPH_METER_R_TOP);
  out.writeChar(1, METER_COL_R, (char)GLYPH_METER_R_BOTTOM);
}

// ---- value/pan bars: slots 2-3, within barWidth ----
static const uint8_t BAR_TRACK_GLYPH[8] = {0x1F, 0, 0, 0, 0, 0, 0, 0x1F};

inline void drawValueBar(LcdWriter &out, uint8_t percent, uint8_t barWidth = LCD_COLUMNS) {
  if (percent > 100)
    percent = 100;

  out.beginCharBatch();
  out.createChar(GLYPH_BAR_TRACK, BAR_TRACK_GLYPH);
  out.endCharBatch();
  for (uint8_t i = 0; i < barWidth; ++i)
    out.writeChar(1, i, (char)GLYPH_BAR_TRACK);

  // The thumb's vertical bar moves one pixel at a time across the 5 columns
  // of its cell, then advances to the next cell.
  uint8_t pixelPos = (uint8_t)((uint16_t)percent * (barWidth * 5 - 1) / 100);
  uint8_t thumbCol = pixelPos / 5;
  uint8_t barCol = pixelPos % 5;
  uint8_t thumbChar[8];
  for (uint8_t row = 0; row < 8; row++)
    thumbChar[row] = (row == 0 || row == 7) ? 0x1F : (uint8_t)(1 << (4 - barCol));

  out.beginCharBatch();
  out.createChar(GLYPH_BAR_THUMB, thumbChar);
  out.endCharBatch();
  out.writeChar(1, thumbCol, (char)GLYPH_BAR_THUMB);
}

// Center-origin variant (pan): same track, thumb semantics 0 = full left,
// 50 = center, 100 = full right.
inline void drawPanBar(LcdWriter &out, uint8_t percent, uint8_t barWidth = LCD_COLUMNS) {
  drawValueBar(out, percent, barWidth);
}

// ---- idle player number: col 17 row 1, slot 2 (shared, see GlyphSlot) ----
inline void drawIdlePlayerNumber(LcdWriter &out, uint8_t player, bool locked) {
  if (locked) {
    // Redefine on every idle redraw: menu bars share slot 2 and may have
    // clobbered the glyph since the last idle screen (the sharing policy).
    // Flush through an explicit batch so the custom glyph is guaranteed to
    // reach the LCD CGRAM before it is written at column 17.
    out.beginCharBatch();
    out.createChar(GLYPH_BAR_TRACK, inverted_numbers[player]);
    out.endCharBatch();
    out.writeChar(1, PLAYER_NUM_COL, (char)GLYPH_BAR_TRACK);
  } else {
    out.writeChar(1, PLAYER_NUM_COL, (char)('0' + (player + 1)));
  }
}

// ---- "sample loaded" confirmation: OK tick at the player-number spot ----
// A clip load that completes successfully flashes the tick below twice at
// col 17 row 1, in place of the player number (the clip-load spinner owns the
// spot during the load itself). Slot 2 is reused: it is SHARED with the idle
// inverted player number and the menu bars, and is redefined on every draw —
// the same sharing policy as drawIdlePlayerNumber().
//
// Glyph shape (5x8, bit 4 = leftmost column):
//   ....X   ....XX   ..XX.   X.XX.   XX...   .X...
// long arm from the top-right down to the bottom vertex, short arm to the
// lower-left.
static const uint8_t OK_CHECK_GLYPH[8] = {0x00, 0x01, 0x03, 0x06, 0x16, 0x1C, 0x08, 0x00};

static const uint8_t OK_FLASH_COUNT = 2;      // number of flashes
static const uint16_t OK_FLASH_HALF_MS = 150; // ms per ON/OFF half-cycle

// Host-testable state machine: started by the loader on success, ticked once
// per loop() from main.cpp, read by every renderer that draws the player
// number (idle overlay and the samples menu).
struct OkFlashState {
  bool active = false;
  bool glyphOn = false;
  uint8_t flashesDone = 0;
  uint32_t lastToggleMs = 0;
};

inline void okFlashStart(OkFlashState &st, uint32_t nowMs) {
  st.active = true;
  st.glyphOn = true;
  st.flashesDone = 0;
  st.lastToggleMs = nowMs;
}

inline void okFlashStop(OkFlashState &st) {
  st.active = false;
}

// True while the flash owns the player-number spot (ON or OFF half-cycle).
inline bool okFlashActive(const OkFlashState &st) {
  return st.active;
}

// True on the ON half-cycles: the tick is drawn, the player number is not.
inline bool okFlashVisible(const OkFlashState &st) {
  return st.active && st.glyphOn;
}

// Advance one half-cycle every OK_FLASH_HALF_MS. Ends after OK_FLASH_COUNT
// flashes with the glyph OFF, so the player number takes the spot back.
inline void okFlashTick(OkFlashState &st, uint32_t nowMs) {
  if (!st.active)
    return;
  // Unsigned subtraction: rollover of millis() is safe here.
  if (nowMs - st.lastToggleMs < OK_FLASH_HALF_MS)
    return;
  st.lastToggleMs = nowMs;
  st.glyphOn = !st.glyphOn;
  if (!st.glyphOn && ++st.flashesDone >= OK_FLASH_COUNT)
    st.active = false;
}

// Draw the tick at the player-number spot (col 17 row 1, slot 2 shared).
inline void drawIdleOkTick(LcdWriter &out) {
  out.beginCharBatch();
  out.createChar(GLYPH_BAR_TRACK, OK_CHECK_GLYPH);
  out.endCharBatch();
  out.writeChar(1, PLAYER_NUM_COL, (char)GLYPH_BAR_TRACK);
}

// The OFF half-cycle: hold the spot blank between the two flashes.
inline void clearIdlePlayerNumber(LcdWriter &out) {
  out.writeChar(1, PLAYER_NUM_COL, ' ');
}

#endif // DISPLAY_COVENANT_H
