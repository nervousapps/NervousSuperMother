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

FLASHMEM inline void customclear() {
  // ensures all custom character slots are clear before new custom
  // characters can be defined.
  byte blank[8] = {B00000, B00000, B00000, B00000, B00000, B00000, B00000, B00000};
  for (int i = 0; i < 8; i++) {
    NervousSuperMother::getInstance()->defineCustomChar(i, blank);
  }
}

FLASHMEM inline void inverted_number_set(long sc_index) {
  customclear();
  // arrays to form one set of custom characters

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

inline void drawFullHeightGauge(byte percent, byte cursor_col) {
  if (percent > 100)
    percent = 100;

  byte filledPixels = (percent * 16 + 50) / 100;
  byte topFill = filledPixels > 8 ? filledPixels - 8 : 0;
  byte bottomFill = filledPixels > 8 ? 8 : filledPixels;
  byte topGlyph[8] = {};
  byte bottomGlyph[8] = {};

  for (byte pixel = 0; pixel < topFill; pixel++)
    topGlyph[7 - pixel] = B11111;
  for (byte pixel = 0; pixel < bottomFill; pixel++)
    bottomGlyph[7 - pixel] = B11111;

  NervousSuperMother::getInstance()->defineCustomChar(5, topGlyph);
  NervousSuperMother::getInstance()->defineCustomChar(6, bottomGlyph);
  lcd.setCursor(cursor_col, 0);
  lcd.write((uint8_t)5);
  lcd.setCursor(cursor_col, 1);
  lcd.write((uint8_t)6);
}

inline void drawDualPeakMeter(byte leftPercent, byte rightPercent) {
  if (leftPercent > 100)
    leftPercent = 100;
  if (rightPercent > 100)
    rightPercent = 100;

  byte leftFilledPixels = (leftPercent * 16 + 50) / 100;
  byte leftTopFill = leftFilledPixels > 8 ? leftFilledPixels - 8 : 0;
  byte leftBottomFill = leftFilledPixels > 8 ? 8 : leftFilledPixels;
  byte leftTopGlyph[8] = {};
  byte leftBottomGlyph[8] = {};

  for (byte pixel = 0; pixel < leftTopFill; pixel++)
    leftTopGlyph[7 - pixel] = B11111;
  for (byte pixel = 0; pixel < leftBottomFill; pixel++)
    leftBottomGlyph[7 - pixel] = B11111;

  byte rightFilledPixels = (rightPercent * 16 + 50) / 100;
  byte rightTopFill = rightFilledPixels > 8 ? rightFilledPixels - 8 : 0;
  byte rightBottomFill = rightFilledPixels > 8 ? 8 : rightFilledPixels;
  byte rightTopGlyph[8] = {};
  byte rightBottomGlyph[8] = {};

  for (byte pixel = 0; pixel < rightTopFill; pixel++)
    rightTopGlyph[7 - pixel] = B11111;
  for (byte pixel = 0; pixel < rightBottomFill; pixel++)
    rightBottomGlyph[7 - pixel] = B11111;

  NervousSuperMother *dev = NervousSuperMother::getInstance();
  dev->beginCustomCharBatch();
  dev->defineCustomChar(2, leftTopGlyph);
  dev->defineCustomChar(3, leftBottomGlyph);
  dev->defineCustomChar(5, rightTopGlyph);
  dev->defineCustomChar(6, rightBottomGlyph);
  dev->endCustomCharBatch();
  lcd.setCursor(16, 0);
  lcd.write((uint8_t)2);
  lcd.setCursor(16, 1);
  lcd.write((uint8_t)3);
  lcd.setCursor(17, 0);
  lcd.write((uint8_t)5);
  lcd.setCursor(17, 1);
  lcd.write((uint8_t)6);
}

#endif