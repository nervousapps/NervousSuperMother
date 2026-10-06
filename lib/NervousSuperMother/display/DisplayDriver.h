#ifndef DisplayDriver_h
#define DisplayDriver_h

#include <LiquidCrystal.h>
#include <string.h>

// CGRAM character bitmaps.
// Allocation (HD44780: 8 slots, 0-7):
//   0 = scrollbar track (vertical bars)
//   1 = scrollbar thumb (vertical bar + horizontal bar)
//   2 = horizontal scroll track (line at bottom)
//   3 = horizontal scroll thumb (vertical bar)
//   4 = icon/play/record/double-height-TOP
//   5 = icon/stop/double-height-BOTTOM
//   6 = icon/loop
//   7 = inverted numbers

// Vertical fill levels (bottom-up). Only 0 and 6 used by allocateBarChars().
static byte VERTICAL_FILL_0[8] = {B00000, B00000, B00000, B00000, B00000, B00000, B00000, B00000};
static byte VERTICAL_FILL_6[8] = {B00000, B00000, B11111, B11111, B11111, B11111, B11111, B11111};

// Horizontal scrollbar characters (2 slots: track + thumb)
// Slot 2 = track (horizontal bars at top and bottom), Slot 3 = thumb (track + vertical bar at center)
static byte HSCROLL_TRACK[8] = {B11111, B00000, B00000, B00000, B00000, B00000, B00000, B11111};

// Setup horizontal scrollbar track character in slot 2
inline void setup_progressbar(LiquidCrystal &lcdRef) {
  lcdRef.createChar(2, HSCROLL_TRACK);
}

class DisplayDriver {
public:
  using CustomDisplayRefresh = void (*)();

private:
  static constexpr byte LCD_NB_COLUMNS = 20;
  static constexpr byte FULL_LINE_LENGTH = 66;
  static constexpr byte REFRESH_BOTH_LINES = (byte)-1;
  static constexpr byte SCROLL_DIVISOR = 100;

  LiquidCrystal &lcdRef;
  char display_lines[2][FULL_LINE_LENGTH + 1];
  char previous_display_lines[2][FULL_LINE_LENGTH + 1];
  byte scrollOffset[2];
  byte scrollTickCounter;
  bool displayBatched;
  // Batch char definition support
  struct CharDef {
    byte slot;
    const byte *map;
  };
  CharDef charQueue[8];
  byte queueCount;
  bool batchMode;
  CustomDisplayRefresh customDisplayRefresh;

public:
  DisplayDriver(LiquidCrystal &lcdRef)
      : lcdRef(lcdRef), displayBatched(false), queueCount(0), batchMode(false),
        customDisplayRefresh(nullptr) {
    memset(display_lines, 0, sizeof(display_lines));
    memset(previous_display_lines, 0, sizeof(previous_display_lines));
    scrollOffset[0] = 0;
    scrollOffset[1] = 0;
    scrollTickCounter = 0;
  }

  void setupLCD() {
    lcdRef.begin(LCD_NB_COLUMNS, 2);
    // Bar graph chars are the default; icons and double-height chars
    // are allocated on-demand via allocateIconChars() and allocateDoubleHeightChars().
    allocateBarChars();
  }

  void writeLineToLCD(byte lineIndex, byte lcdRow) {
    if (displayBatched)
      return;
    size_t len = strlen(display_lines[lineIndex]);
    // Print columns 0-15
    char part1[17];
    for (byte i = 0; i < 16; i++) {
      if (len <= LCD_NB_COLUMNS) {
        part1[i] = (i < len) ? display_lines[lineIndex][i] : ' ';
      } else {
        byte pos = scrollOffset[lineIndex] + i;
        part1[i] = (pos < len) ? display_lines[lineIndex][pos] : ' ';
      }
    }
    part1[16] = '\0';
    lcdRef.setCursor(0, lcdRow);
    lcdRef.print(part1);
    // Print columns 18-19
    char part2[3];
    for (byte i = 0; i < 2; i++) {
      byte col = 18 + i;
      if (len <= LCD_NB_COLUMNS) {
        part2[i] = (col < len) ? display_lines[lineIndex][col] : ' ';
      } else {
        byte pos = scrollOffset[lineIndex] + col;
        part2[i] = (pos < len) ? display_lines[lineIndex][pos] : ' ';
      }
    }
    part2[2] = '\0';
    lcdRef.setCursor(18, lcdRow);
    lcdRef.print(part2);
  }

  void writeLineToLCDIfChanged(byte lineIndex, byte lcdRow) {
    if (strcmp(display_lines[lineIndex], previous_display_lines[lineIndex]) != 0) {
      writeLineToLCD(lineIndex, lcdRow);
      strcpy(previous_display_lines[lineIndex], display_lines[lineIndex]);
    }
  }

  void updateLine(byte line_nb, const char *line) {
    if (line_nb == REFRESH_BOTH_LINES) {
      writeLineToLCD(0, 0);
      writeLineToLCD(1, 1);
      return;
    }
    byte idx = line_nb - 1;
    if (idx >= 2)
      return;
    memset(display_lines[idx], 0, sizeof(display_lines[idx]));
    snprintf(display_lines[idx], sizeof(display_lines[idx]), "%s", line);
    scrollOffset[idx] = 0;
  }

  void updateLine(byte line_nb, const __FlashStringHelper *line) {
    if (line_nb == REFRESH_BOTH_LINES) {
      writeLineToLCD(0, 0);
      writeLineToLCD(1, 1);
      return;
    }
    byte idx = line_nb - 1;
    if (idx >= 2)
      return;
    memset(display_lines[idx], 0, sizeof(display_lines[idx]));
    strncpy_P(display_lines[idx], (PGM_P)line, sizeof(display_lines[idx]) - 1);
    scrollOffset[idx] = 0;
  }

  void updateOneChar(byte line_nb, char one_char, int index) {
    if (index < 0 || index >= LCD_NB_COLUMNS || line_nb < 1 || line_nb > 2)
      return;
    byte idx = line_nb - 1;
    display_lines[idx][index] = one_char;
  }

  void writeChar(byte lcdRow, byte lcdCol, char c) {
    lcdRef.setCursor(lcdCol, lcdRow);
    lcdRef.print(c);
  }

  // Draw a horizontal scrollbar on row 1 using slots 2 (track) and 3 (thumb).
  // Track: horizontal bars at top and bottom. Thumb: vertical bar that moves pixel-by-pixel across the cell.
  // Thumb is dynamically loaded based on column position to show vertical bar at correct position.
  //
  // barWidth limits the track and thumb to cols 0..(barWidth-1). When a percentage
  // label is printed starting at barWidth, the visible bar must not extend past it.
  void drawProgressbar(byte percent, byte barWidth = LCD_NB_COLUMNS) {
    // Load track character into slot 2
    beginCustomCharBatch();
    defineCustomChar(2, HSCROLL_TRACK);
    endCustomCharBatch();
    lcdRef.setCursor(0, 1);
    // Draw track from col 0 to col (barWidth-1)
    for (byte i = 0; i < barWidth; ++i) {
      lcdRef.setCursor(i, 1);
      lcdRef.write((uint8_t)2); // track
    }
    // Build thumb character; the vertical bar moves one pixel at a time across
    // the 5 columns of its cell (barCol 0-4), then advances to the next cell
    // (thumbCol), giving 100 pixel positions across barWidth columns x 5 pixels.
    byte pixelPos = map(percent, 0, 100, 0, barWidth * 5 - 1); // 0 to (barWidth*5-1)
    byte thumbCol = pixelPos / 5;  // 0..(barWidth-1) (character column)
    byte barCol = pixelPos % 5;    // 0-4 (sub-column within the character)
    byte thumbChar[8];
    for (byte row = 0; row < 8; row++) {
      if (row == 0 || row == 7) {
        thumbChar[row] = B11111; // top/bottom horizontal bar
      } else {
        thumbChar[row] = (1 << (4 - barCol)) | B00000; // vertical bar at barCol position
      }
    }
    // Load thumb into slot 3
    beginCustomCharBatch();
    defineCustomChar(3, thumbChar);
    endCustomCharBatch();
    // Draw thumb at position
    lcdRef.setCursor(thumbCol, 1);
    lcdRef.write((uint8_t)3); // thumb
  }

  // Draw a pan bar on row 1 with vertical bar that moves left/right from center.
  // percent: 0 = full left, 50 = center, 100 = full right.
  //
  // barWidth limits the track and thumb to cols 0..(barWidth-1). Pass 14 when a
  // percentage label is printed at col 14.
  void drawPanBar(byte percent, byte barWidth = LCD_NB_COLUMNS) {
    // Load track character into slot 2
    beginCustomCharBatch();
    defineCustomChar(2, HSCROLL_TRACK);
    endCustomCharBatch();
    lcdRef.setCursor(0, 1);
    // Draw track from col 0 to col (barWidth-1)
    for (byte i = 0; i < barWidth; ++i) {
      lcdRef.setCursor(i, 1);
      lcdRef.write((uint8_t)2); // track
    }
    // Build thumb character; the vertical bar moves one pixel at a time across
    // the 5 columns of its cell (barCol 0-4), then advances to the next cell
    // (thumbCol), giving 100 pixel positions across barWidth columns x 5 pixels.
    byte pixelPos = map(percent, 0, 100, 0, barWidth * 5 - 1); // 0 to (barWidth*5-1)
    byte thumbCol = pixelPos / 5;  // 0..(barWidth-1) (character column)
    byte barCol = pixelPos % 5;    // 0-4 (sub-column within the character)
    byte thumbChar[8];
    for (byte row = 0; row < 8; row++) {
      if (row == 0 || row == 7) {
        thumbChar[row] = B11111; // top/bottom horizontal bar
      } else {
        thumbChar[row] = (1 << (4 - barCol)); // vertical bar at barCol position
      }
    }
    // Load thumb into slot 3
    beginCustomCharBatch();
    defineCustomChar(3, thumbChar);
    endCustomCharBatch();
    // Draw thumb at position
    lcdRef.setCursor(thumbCol, 1);
    lcdRef.write((uint8_t)3); // thumb (vertical bar)
  }

  void refreshDisplay(bool force = false) {
    scrollTickCounter++;
    bool advanceScroll = (scrollTickCounter >= SCROLL_DIVISOR);
    if (advanceScroll) {
      scrollTickCounter = 0;
    }
    for (byte i = 0; i < 2; i++) {
      size_t len = strlen(display_lines[i]);
      if (len > LCD_NB_COLUMNS) {
        bool scrolled = false;
        if (advanceScroll) {
          scrollOffset[i]++;
          if (scrollOffset[i] >= len) {
            scrollOffset[i] = 0;
          }
          scrolled = true;
        }
        if (scrolled || strcmp(display_lines[i], previous_display_lines[i]) != 0) {
          writeLineToLCD(i, i);
          strcpy(previous_display_lines[i], display_lines[i]);
        }
      } else if (force) {
        writeLineToLCD(i, i);
        strcpy(previous_display_lines[i], display_lines[i]);
      } else {
        writeLineToLCDIfChanged(i, i);
      }
    }
    if (customDisplayRefresh != nullptr) {
      customDisplayRefresh();
    }
  }

  void beginDisplayBatch() {
    displayBatched = true;
  }
  void endDisplayBatch() {
    displayBatched = false;
    writeLineToLCD(0, 0);
    writeLineToLCD(1, 1);
  }

  void setCustomDisplayRefresh(CustomDisplayRefresh fptr) {
    customDisplayRefresh = fptr;
  }

  // New methods for custom character management
  void defineCustomChar(byte slot, const byte bitmap[8]) {
    if (batchMode) {
      if (queueCount < 8) {
        charQueue[queueCount].slot = slot;
        charQueue[queueCount].map = bitmap;
        queueCount++;
      }
    } else {
      lcdRef.createChar(slot, bitmap);
    }
  }

  void beginCustomCharBatch() {
    batchMode = true;
    queueCount = 0;
  }

  void endCustomCharBatch() {
    batchMode = false;
    for (byte i = 0; i < queueCount; i++) {
      lcdRef.createChar(charQueue[i].slot, charQueue[i].map);
    }
    queueCount = 0;
  }

  void loadAllCustomChars() {
    // HD44780 supports only CGRAM slots 0-7 (8 total).
    //  0 = scrollbar track (vertical bars)
    //  1 = scrollbar thumb (vertical bar + horizontal bar)
    //  2-3 = bar graph / progress bar (empty/full)
    //  4-6 = free for icons, double-height, record icon
    //  7 = inverted numbers
    // Scrollbar and bar chars are loaded on-demand.
    allocateBarChars();
  }

  // Bar graph chars at slots 2-3 (2 vertical fill levels); slot 7 reserved for icons/inverted numbers.
  // Slot 0 = scrollbar track, Slot 1 = scrollbar thumb.
  // Use allocateBarChars() when bar graph/peak meter is needed.
  void allocateBarChars() {
    beginCustomCharBatch();
    defineCustomChar(2, VERTICAL_FILL_0);  // Empty
    defineCustomChar(3, VERTICAL_FILL_6);  // Full
    endCustomCharBatch();
  }

};

#endif