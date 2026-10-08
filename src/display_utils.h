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

static bool previously_inverted = true;
static long last_special_char_value = -1;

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

FLASHMEM inline void inverted_number_set(long sc_index) {
  // Do NOT call customclear() - it would clear scrollbar (slots 0,1) and bar graph (slots 2,3)
  // CGRAM allocation:
  //  0 = scrollbar track
  //  1 = scrollbar thumb
  //  2-3 = bar graph / progress bar (empty/full)
  //  7 = inverted numbers
  //  4-6 = free for icons, double-height, etc.

  NervousSuperMother::getInstance()->allocateBarChars();
  NervousSuperMother::getInstance()->defineCustomChar(7, inverted_numbers[sc_index]);
}

inline void write_special_char(long sc_index, bool inverted) {
  if (sc_index == last_special_char_value &&
      inverted == previously_inverted) // skip redundant writes
  {
    return;
  }

  if (inverted) {
    // Load custom char before setting cursor !!!
    if (!previously_inverted) {
      previously_inverted = true;
      inverted_number_set(sc_index);
    }
    NervousSuperMother::getInstance()->writeChar(0, 19, (char)7);
  } else {
    lcd.setCursor(19, 0);
    lcd.print(sc_index + 1);
    previously_inverted = false;
  }
  last_special_char_value = sc_index;
}

inline void drawDualPeakMeter(byte leftPercent, byte rightPercent) {
  if (leftPercent > 100)
    leftPercent = 100;
  if (rightPercent > 100)
    rightPercent = 100;

  // Map 0-100% to 0-16 filled pixels (2 rows x 8 pixels), filled bottom-to-top.
  byte leftFilledPixels = (leftPercent * 16 + 50) / 100;
  byte rightFilledPixels = (rightPercent * 16 + 50) / 100;

  // Cache: only rewrite CGRAM (slots 2-5) when filled pixel counts change.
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

    // Load all 4 bar-graph chars in one batch (slots 2,3 for left; 4,5 for right)
    NervousSuperMother *dev = NervousSuperMother::getInstance();
    dev->beginCustomCharBatch();
    dev->defineCustomChar(2, leftTopGlyph);
    dev->defineCustomChar(3, leftBottomGlyph);
    dev->defineCustomChar(4, rightTopGlyph);
    dev->defineCustomChar(5, rightBottomGlyph);
    dev->endCustomCharBatch();
  }

  // Column 16 = left meter, Column 17 = right meter
  // Row 0 = top, Row 1 = bottom
  lcd.setCursor(16, 0);
  lcd.write((uint8_t)2); // left top
  lcd.setCursor(16, 1);
  lcd.write((uint8_t)3); // left bottom
  lcd.setCursor(17, 0);
  lcd.write((uint8_t)4); // right top
  lcd.setCursor(17, 1);
  lcd.write((uint8_t)5); // right bottom
}

#endif