#ifndef Display_Utils_h
#define Display_Utils_h

// ============================================================
// DISPLAY UTILS (target side): the LcdWriter adapter plus no-arg convenience
// wrappers. The covenant itself (columns, CGRAM slot ownership, drawing
// helpers) lives in display_covenant.h and is host-testable.
// ============================================================

#include "Arduino.h"
#include "display_covenant.h"
#include "main_utils.h"
#include <NervousSuperMother.h>

#ifndef DEVICE
#define DEVICE
inline NervousSuperMother *device = NervousSuperMother::getInstance();
#endif

// Target adapter: forwards the display output seam to the device driver
// (CGRAM batching included), so no helper ever touches the global lcd.
class DeviceLcdWriter : public LcdWriter {
public:
  void writeChar(uint8_t row, uint8_t col, char c) override {
    NervousSuperMother::getInstance()->writeChar(row, col, c);
  }
  void printAt(uint8_t row, uint8_t col, const char *text) override {
    lcd.setCursor(col, row);
    lcd.print(text);
  }
  void createChar(uint8_t slot, const uint8_t bitmap[8]) override {
    NervousSuperMother::getInstance()->defineCustomChar(slot, bitmap);
  }
  void beginCharBatch() override {
    NervousSuperMother::getInstance()->beginCustomCharBatch();
  }
  void endCharBatch() override {
    NervousSuperMother::getInstance()->endCustomCharBatch();
  }
};

inline LcdWriter &lcdOut() {
  static DeviceLcdWriter writer;
  return writer;
}

// No-arg convenience wrappers (existing call sites stay unchanged).
inline void drawLeftScrollbar(int index, int count) {
  drawLeftScrollbar(lcdOut(), index, count);
}
inline void drawDualPeakMeter(byte leftPercent, byte rightPercent) {
  drawDualPeakMeter(lcdOut(), leftPercent, rightPercent);
}
inline void drawValueBar(byte percent, byte barWidth = LCD_COLUMNS) {
  drawValueBar(lcdOut(), percent, barWidth);
}
inline void drawPanBar(byte percent, byte barWidth = LCD_COLUMNS) {
  drawPanBar(lcdOut(), percent, barWidth);
}
inline void drawIdlePlayerNumber(uint8_t player, bool locked) {
  drawIdlePlayerNumber(lcdOut(), player, locked);
}
inline void drawIdleOkTick() {
  drawIdleOkTick(lcdOut());
}
inline void clearIdlePlayerNumber() {
  clearIdlePlayerNumber(lcdOut());
}

#endif
