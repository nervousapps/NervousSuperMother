#ifndef LcdWriter_h
#define LcdWriter_h

// ============================================================
// LCD WRITER — the display output seam.
//
// Everything the firmware draws (meter, scrollbars, value bars, player
// number) goes through this interface, never straight to a global lcd. The
// target adapter forwards to NervousSuperMother / DisplayDriver; host tests
// use a fake that records calls, which makes the CONTEXT.md layout covenant
// executable instead of a comment.
//
// Pure: no Arduino/LiquidCrystal includes.
// ============================================================

#include <stdint.h>

struct LcdWriter {
  // setCursor(col, row) + write(c). Glyph slots are written as their index
  // (0-7) cast to char, exactly as LiquidCrystal handles them.
  virtual void writeChar(uint8_t row, uint8_t col, char c) = 0;
  // setCursor(col, row) + print(text)
  virtual void printAt(uint8_t row, uint8_t col, const char *text) = 0;
  // Define a CGRAM glyph (HD44780 slots 0-7)
  virtual void createChar(uint8_t slot, const uint8_t bitmap[8]) = 0;

  // Optional batching of CGRAM definitions (a createChar costs ~300us on the
  // real display; batching groups them). No-ops for fakes and simple writers.
  virtual void beginCharBatch() {}
  virtual void endCharBatch() {}

  virtual ~LcdWriter() {}
};

#endif
