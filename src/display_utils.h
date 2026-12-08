#ifndef Display_Utils_h
#define Display_Utils_h

#include "Arduino.h"
#include "main_utils.h"
#include <ArduinoJson.h>
#include <NervousSuperMother.h>

#ifndef DEVICE
#define DEVICE
inline NervousSuperMother *device = NervousSuperMother::getInstance();
#endif

static const byte inverted_numbers[8][8] = {
  {B11111, B11011, B10011, B11011, B11011, B11011, B11011, B11111}, //  [0] 1 OP invers
  {B11111, B11011, B10101, B11101, B11011, B10111, B10001, B11111}, //  [1] 2 OP invers
  {B11111, B10001, B11101, B11011, B11101, B10101, B11011, B11111}, //  [2] 3 OP invers
  {B11111, B10111, B10111, B10101, B10001, B11101, B11101, B11111}, //  [3] 4 OP invers
  {B11111, B10001, B10111, B10011, B11101, B11101, B10011, B11111}, //  [4] 5 OP invers
  {B11111, B11001, B10111, B10011, B10101, B10101, B11011, B11111}, //  [5] 6 OP invers
  {B11111, B10001, B11101, B11101, B11101, B11101, B11101, B11111}, //  [6] 7 OP invers
  {B11111, B11011, B10101, B10101, B11011, B10101, B10101, B11011}, //  [7] 8 OP invers
};

// Left scrollbar at column 0, shared by idle lists, LCDML menu lists and the
// control-map list pages. Slot 0 = track (both rows), slot 1 = thumb.
// count <= 0 only resets the thumb cache (no LCD writes) for non-list modes.
inline void drawLeftScrollbar(int index, int count) {
  static const byte track[8] = {B10001, B10001, B10001, B10001, B10001, B10001, B10001, B10001};
  static bool trackLoaded = false;
  static int8_t lastThumbPixel = -1;
  static bool lastLargeList = false;

  if (count <= 0) {
    lastThumbPixel = -1;
    lastLargeList = false;
    return;
  }

  if (!trackLoaded) {
    NervousSuperMother::getInstance()->defineCustomChar(0, track);
    trackLoaded = true;
  }

  // Thumb position in pixels: 0-15 across 2 rows x 8 pixels
  uint8_t thumbPixel = (count <= 1) ? 0 : (uint8_t)((15 * index) / (count - 1));
  bool largeList = count > 20;

  // Rebuild the thumb glyph only when position or style changed (CGRAM flicker)
  if (thumbPixel != (uint8_t)lastThumbPixel || largeList != lastLargeList) {
    lastThumbPixel = (int8_t)thumbPixel;
    lastLargeList = largeList;
    byte thumbChar[8];
    uint8_t barRow = thumbPixel % 8;
    if (largeList) {
      for (byte row = 0; row < 8; row++)
        thumbChar[row] = (row == barRow) ? B11111 : B10001;
    } else {
      if (barRow > 6)
        barRow = 6;
      for (byte row = 0; row < 8; row++)
        thumbChar[row] = (row == barRow || row == barRow + 1) ? B11111 : B10001;
    }
    NervousSuperMother::getInstance()->defineCustomChar(1, thumbChar);
  }

  NervousSuperMother::getInstance()->writeChar(0, 0, (char)0);
  NervousSuperMother::getInstance()->writeChar(1, 0, (char)0);
  NervousSuperMother::getInstance()->writeChar(thumbPixel / 8, 0, (char)1);
}

// CGRAM allocation (8 slots total):
//  0-1 = idle scrollbar track/thumb
//  2   = inverted player number (idle) / bar track (menus)
//  3   = bar thumb (menus)
//  4-7 = peak meter, dedicated so scrollbars and menu bars never clobber it
// The peak meter is ALWAYS drawn at the right end of the LCD:
// column 18 = left channel, column 19 = right channel (rows 0/1 = top/bottom).
inline void drawDualPeakMeter(byte leftPercent, byte rightPercent) {
  if (leftPercent > 100)
    leftPercent = 100;
  if (rightPercent > 100)
    rightPercent = 100;

  // Map 0-100% to 0-16 filled pixels (2 rows x 8 pixels), filled bottom-to-top.
  byte leftFilledPixels = (leftPercent * 16 + 50) / 100;
  byte rightFilledPixels = (rightPercent * 16 + 50) / 100;

  // Cache: only rewrite CGRAM (slots 4-7) when filled pixel counts change.
  // Each createChar takes ~300us; 4 chars = ~1200us of LCD busy time per frame.
  static byte lastLeftFilledPixels = 255;
  static byte lastRightFilledPixels = 255;
  if (leftFilledPixels != lastLeftFilledPixels || rightFilledPixels != lastRightFilledPixels) {
    lastLeftFilledPixels = leftFilledPixels;
    lastRightFilledPixels = rightFilledPixels;
    byte leftTopFill = leftFilledPixels > 8 ? leftFilledPixels - 8 : 0;
    byte leftBottomFill = leftFilledPixels > 8 ? 8 : leftFilledPixels;
    byte rightTopFill = rightFilledPixels > 8 ? rightFilledPixels - 8 : 0;
    byte rightBottomFill = rightFilledPixels > 8 ? 8 : rightFilledPixels;

    // Generate bar-graph characters bottom-to-top (row 7 down to row 0 filled).
    byte leftTopGlyph[8] = {};
    byte leftBottomGlyph[8] = {};
    byte rightTopGlyph[8] = {};
    byte rightBottomGlyph[8] = {};

    for (byte pixel = 0; pixel < leftTopFill; pixel++)
      leftTopGlyph[7 - pixel] = B11111;
    for (byte pixel = 0; pixel < leftBottomFill; pixel++)
      leftBottomGlyph[7 - pixel] = B11111;
    for (byte pixel = 0; pixel < rightTopFill; pixel++)
      rightTopGlyph[7 - pixel] = B11111;
    for (byte pixel = 0; pixel < rightBottomFill; pixel++)
      rightBottomGlyph[7 - pixel] = B11111;

    // Load all 4 bar-graph chars in one batch (slots 4,5 = left; 6,7 = right)
    NervousSuperMother *dev = NervousSuperMother::getInstance();
    dev->beginCustomCharBatch();
    dev->defineCustomChar(4, leftTopGlyph);
    dev->defineCustomChar(5, leftBottomGlyph);
    dev->defineCustomChar(6, rightTopGlyph);
    dev->defineCustomChar(7, rightBottomGlyph);
    dev->endCustomCharBatch();
  }

  // Right end of the LCD: column 18 = left meter, column 19 = right meter
  // Row 0 = top, Row 1 = bottom
  lcd.setCursor(18, 0);
  lcd.write((uint8_t)4); // left top
  lcd.setCursor(18, 1);
  lcd.write((uint8_t)5); // left bottom
  lcd.setCursor(19, 0);
  lcd.write((uint8_t)6); // right top
  lcd.setCursor(19, 1);
  lcd.write((uint8_t)7); // right bottom
}

#endif