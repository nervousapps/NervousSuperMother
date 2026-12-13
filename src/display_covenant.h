#ifndef DISPLAY_COVENANT_H
#define DISPLAY_COVENANT_H

// ============================================================
// DISPLAY COVENANT — the CONTEXT.md layout rules, in code.
//
//   columns 18-19 : the dual peak meter, always (every screen), CGRAM 4-7
//   column 0      : the left scrollbar (lists), CGRAM 0-1
//   slots 2-3     : value/pan bars; slot 2 is SHARED with the inverted player
//                   number, which is redefined on every redraw
//   column 17 row 1 : player number (Players list / Samples menu); the
//                   clip-load spinner steals it during a load, and the
//                   "sample loaded" OK tick flashes there twice after a load
//   cols 14-16    : the hardware-parameter overlay — label on row 0, value on
//                   row 1, aligned — drawn on every screen (the main menu
//                   list is the home screen); the last columns still free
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
static const uint8_t PLAYER_NUM_COL = 17; // row 1 (Players list / Samples menu); spinner steals it
static const uint8_t SCROLLBAR_COL = 0;
// Hardware-parameter overlay: the last columns still free after the meter
// (cols 18-19, both rows) and the player number (col 17 row 1). Label and
// value share the SAME columns, so they read as one aligned block.
static const uint8_t HW_PARAM_LABEL_COL = 14; // row 0: label, cols 14-16
static const uint8_t HW_PARAM_VALUE_COL = 14; // row 1: value, cols 14-16

// CGRAM slot ownership (HD44780: 8 slots)
enum GlyphSlot : uint8_t {
  GLYPH_SCROLL_TRACK = 0,
  GLYPH_SCROLL_THUMB = 1,
  // Shared: menu value/pan bars AND the inverted player number (drawn by the
  // menus). Both are redefined on every draw — that regeneration is the
  // sharing policy.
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
// The tube is 16 pixels tall (2 rows x 8). The thumb marks the proportional
// position; `cursorRow` (0/1) is the display row that currently holds the
// selected list line, and that cell of the tube is BRACKETED, so the selected
// line is readable at a glance — the thumb alone lands on the wrong row for
// odd counts (a 9-item list, cursor 3: the thumb sits in row 0 while the
// selected line is on row 1).
//
// The bracketed cell and the thumb cell need different glyphs, but only two
// CGRAM slots exist, so the slots are shared per frame:
//   thumb NOT in the bracketed cell: slot 0 = thumb, slot 1 = bracket
//   thumb in the bracketed cell    : slot 0 = tube,  slot 1 = bracket + thumb
// A slot is redefined only when its 8 bytes change (a createChar costs
// ~300us), which is what keeps the LCD free of CGRAM flicker.
//
// count <= 0 only resets the caches (no LCD writes) for non-list modes.
inline void drawLeftScrollbar(LcdWriter &out, int index, int count, int cursorRow = -1) {
  static const uint8_t track[8] = {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11};
  static uint8_t lastGlyph[2][8];
  static bool glyphValid[2] = {false, false};

  if (count <= 0) {
    glyphValid[0] = glyphValid[1] = false;
    return;
  }

  if (displayCovenantResetFlag()) {
    glyphValid[0] = glyphValid[1] = false;
    displayCovenantResetFlag() = false;
  }

  auto defineSlot = [&out](uint8_t slot, const uint8_t bitmap[8]) {
    if (glyphValid[slot] && memcmp(lastGlyph[slot], bitmap, 8) == 0)
      return;
    memcpy(lastGlyph[slot], bitmap, 8);
    glyphValid[slot] = true;
    out.createChar(slot, bitmap);
  };

  // Thumb position in pixels: 0-15 across 2 rows x 8 pixels
  uint8_t thumbPixel = (count <= 1) ? 0 : (uint8_t)((15 * index) / (count - 1));
  bool largeList = count > 20;
  uint8_t thumbRow = thumbPixel / 8;
  uint8_t barRow = thumbPixel % 8;
  if (!largeList && barRow > 6)
    barRow = 6; // a 2-row bar stays inside the cell

  auto isBarRow = [&](uint8_t row) { return row == barRow || (!largeList && row == barRow + 1); };

  if (cursorRow < 0 || cursorRow > 1) {
    // No bracketed row: the plain tube plus the thumb (slot 0 tracks both rows).
    uint8_t thumbChar[8];
    for (uint8_t row = 0; row < 8; row++)
      thumbChar[row] = isBarRow(row) ? 0x1F : track[row];
    defineSlot(GLYPH_SCROLL_TRACK, track);
    defineSlot(GLYPH_SCROLL_THUMB, thumbChar);
    out.writeChar(0, SCROLLBAR_COL, (char)GLYPH_SCROLL_TRACK);
    out.writeChar(1, SCROLLBAR_COL, (char)GLYPH_SCROLL_TRACK);
    out.writeChar(thumbRow, SCROLLBAR_COL, (char)GLYPH_SCROLL_THUMB);
    return;
  }

  bool thumbed = (thumbRow == (uint8_t)cursorRow);

  // The bracketed cell: the tube with caps, and the thumb bar showing through
  // when the thumb sits inside it.
  uint8_t bracketChar[8];
  for (uint8_t row = 0; row < 8; row++) {
    uint8_t bits = track[row];
    if (row == 0 || row == 7)
      bits = 0x1F; // the caps
    if (thumbed && isBarRow(row))
      bits = 0x1F; // the bar shows through the bracket
    bracketChar[row] = bits;
  }

  uint8_t otherChar[8];
  for (uint8_t row = 0; row < 8; row++)
    otherChar[row] = isBarRow(row) ? 0x1F : track[row];

  uint8_t otherRow = thumbed ? (uint8_t)(1 - cursorRow) : thumbRow;

  defineSlot(GLYPH_SCROLL_THUMB, bracketChar);
  defineSlot(GLYPH_SCROLL_TRACK, thumbed ? track : otherChar);
  out.writeChar((uint8_t)cursorRow, SCROLLBAR_COL, (char)GLYPH_SCROLL_THUMB);
  out.writeChar(otherRow, SCROLLBAR_COL, (char)GLYPH_SCROLL_TRACK);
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

// ---- player number at col 17 row 1, slot 2 (shared, see GlyphSlot) ----
// Drawn by the menus (Players list / Samples menu, see drawMenuPlayerNumber):
// the main menu list IS the home screen, so there is no separate home-screen
// renderer for it. Slot 2 is SHARED with the menu bars and is redefined on
// every draw — that regeneration is the sharing policy.

// ---- "sample loaded" confirmation: OK tick at the player-number spot ----
// A clip load that completes successfully flashes the tick below twice at
// col 17 row 1, in place of the player number (the clip-load spinner owns the
// spot during the load itself). Slot 2 is reused: it is SHARED with the
// inverted player number and the menu bars, and is redefined on every draw.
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
// number (the Players list and the Samples menu).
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

// ---- hardware parameter overlay: the last free columns, every screen ----
// When a hardware control (slider, pot, switch, trigger, CV) moves a
// parameter, the change is echoed by the parameter's 3-letter label on row 0
// and its formatted value on row 1, both at cols 14-16 (aligned). The main
// menu list is the home screen, so the overlay is drawn on every screen; the
// player number keeps col 17 row 1 and the meter owns cols 18-19 on both rows.
// The overlay is transient: every hardware move re-arms it, and once
// HW_PARAM_OVERLAY_MS passes without a move it blanks out again.
static const uint8_t HW_PARAM_OVERLAY_WIDTH = 3;
static const unsigned long HW_PARAM_OVERLAY_MS = 2000; // 2s without a hardware move

// Copy at most 3 characters, space-padded: a shorter label/value leaves no
// stale glyph behind on the next draw.
inline void hwParamOverlayText(char (&dst)[4], const char *src) {
  memset(dst, ' ', HW_PARAM_OVERLAY_WIDTH);
  dst[HW_PARAM_OVERLAY_WIDTH] = '\0';
  if (!src)
    return;
  size_t n = 0;
  while (n < HW_PARAM_OVERLAY_WIDTH && src[n] != '\0')
    n++;
  memcpy(dst, src, n);
}

inline void drawHardwareParamOverlay(LcdWriter &out, const char *label, const char *value) {
  out.printAt(0, HW_PARAM_LABEL_COL, label);
  out.printAt(1, HW_PARAM_VALUE_COL, value);
}

// Blank both cells when the timeout expires. A screen that owns those columns
// (an open parameter page's value label) redraws them right after — see
// renderDisplayOverlay in main.cpp.
inline void clearHardwareParamOverlay(LcdWriter &out) {
  out.printAt(0, HW_PARAM_LABEL_COL, "   ");
  out.printAt(1, HW_PARAM_VALUE_COL, "   ");
}

#endif // DISPLAY_COVENANT_H
