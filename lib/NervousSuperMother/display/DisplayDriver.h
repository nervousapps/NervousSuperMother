#ifndef DisplayDriver_h
#define DisplayDriver_h

#include <LiquidCrystal.h>
#include <string.h>

// Custom character definitions for progress bar.
// Guarded: Display.h already defines these when both headers are included together.
#ifndef PROGRESSBAR_CHARS_DEFINED
#define PROGRESSBAR_CHARS_DEFINED
static byte START_DIV_0_OF_1[8] = {B01111, B11000, B10000, B10000, B10000, B10000, B11000, B01111};
static byte START_DIV_1_OF_1[8] = {B01111, B11000, B10011, B10111, B10111, B10011, B11000, B01111};
static byte DIV_0_OF_2[8] = {B11111, B00000, B00000, B00000, B00000, B00000, B00000, B11111};
static byte DIV_1_OF_2[8] = {B11111, B00000, B11000, B11000, B11000, B11000, B00000, B11111};
static byte DIV_2_OF_2[8] = {B11111, B00000, B11011, B11011, B11011, B11011, B00000, B11111};
static byte END_DIV_0_OF_1[8] = {B11110, B00011, B00001, B00001, B00001, B00001, B00011, B11110};
static byte END_DIV_1_OF_1[8] = {B11110, B00011, B11001, B11101, B11101, B11001, B00011, B11110};
#endif

// Bar graph fill-level characters (bottom-up fill: 0, 2, 4, 6, 8 filled rows).
static byte BAR_EMPTY[8] = {B00000, B00000, B00000, B00000, B00000, B00000, B00000, B00000};
static byte BAR_QUARTER[8] = {B00000, B00000, B00000, B00000, B00000, B00000, B11111, B11111};
static byte BAR_HALF[8] = {B00000, B00000, B00000, B00000, B11111, B11111, B11111, B11111};
static byte BAR_THREE_QUARTER[8] = {B00000, B00000, B11111, B11111, B11111, B11111, B11111, B11111};
static byte BAR_FULL[8] = {B11111, B11111, B11111, B11111, B11111, B11111, B11111, B11111};

// Status icon characters.
static byte PLAY_ICON[8] = {B00100, B01110, B11111, B11111, B11111, B01110, B00100, B00000};
static byte STOP_ICON[8] = {B01110, B11111, B11111, B11111, B11111, B11111, B11111, B01110};
static byte LOOP_ICON[8] = {B00100, B01110, B10001, B10001, B10011, B01100, B00100, B00000};
static byte RECORD_ICON[8] = {B00100, B01110, B11111, B11111, B11111, B11111, B01110, B00100};

// Double-height segment characters.
static byte DH_TOP_LEFT[8] = {B11111, B11111, B11111, B11111, B00000, B00000, B00000, B00000};
static byte DH_TOP_RIGHT[8] = {B11111, B11111, B11111, B11111, B00000, B00000, B00000, B00000};
static byte DH_BOTTOM_LEFT[8] = {B00000, B00000, B00000, B00000, B11111, B11111, B11111, B11111};
static byte DH_BOTTOM_RIGHT[8] = {B00000, B00000, B00000, B00000, B11111, B11111, B11111, B11111};

// Setup progress bar characters on an LCD instance
inline void setup_progressbar(LiquidCrystal &lcdRef) {
  lcdRef.createChar(0, START_DIV_0_OF_1);
  lcdRef.createChar(1, START_DIV_1_OF_1);
  lcdRef.createChar(2, DIV_0_OF_2);
  lcdRef.createChar(3, DIV_1_OF_2);
  lcdRef.createChar(4, DIV_2_OF_2);
  lcdRef.createChar(5, END_DIV_0_OF_1);
  lcdRef.createChar(6, END_DIV_1_OF_1);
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

  void drawProgressbar(byte percent) {
    lcdRef.setCursor(0, 1);
    byte nb_columns = map(percent, 0, 100, 0, LCD_NB_COLUMNS * 2 - 2);
    for (byte i = 0; i < LCD_NB_COLUMNS; ++i) {
      lcdRef.setCursor(i, 1);
      if (i == 0) {
        if (nb_columns > 0) {
          lcdRef.write(1);
          nb_columns -= 1;
        } else {
          lcdRef.write((byte)0);
        }
      } else if (i == LCD_NB_COLUMNS - 1) {
        if (nb_columns > 0) {
          lcdRef.write(6);
        } else {
          lcdRef.write(5);
        }
      } else {
        if (nb_columns >= 2) {
          lcdRef.write(4);
          nb_columns -= 2;
        } else if (nb_columns == 1) {
          lcdRef.write(3);
          nb_columns -= 1;
        } else {
          lcdRef.write(2);
        }
      }
    }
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
    // HD44780 supports only CGRAM slots 0-7 (8 total). Progress bar chars
    // occupy slots 0-6. Bar graph fill levels, icons, and double-height
    // segments must be loaded on-demand via allocateBarChars(),
    // allocateIconChars(), and allocateDoubleHeightChars() respectively,
    // as they share slots with the progress bar set.
    lcdRef.createChar(0, START_DIV_0_OF_1);
    lcdRef.createChar(1, START_DIV_1_OF_1);
    lcdRef.createChar(2, DIV_0_OF_2);
    lcdRef.createChar(3, DIV_1_OF_2);
    lcdRef.createChar(4, DIV_2_OF_2);
    lcdRef.createChar(5, END_DIV_0_OF_1);
    lcdRef.createChar(6, END_DIV_1_OF_1);
  }

  // Bar graph chars at slots 0-4; overwrites progressbar chars.
  // Use allocateBarChars() when bar graph is needed.
  void allocateBarChars() {
    beginCustomCharBatch();
    defineCustomChar(0, BAR_EMPTY);
    defineCustomChar(1, BAR_QUARTER);
    defineCustomChar(2, BAR_HALF);
    defineCustomChar(3, BAR_THREE_QUARTER);
    defineCustomChar(4, BAR_FULL);
    endCustomCharBatch();
  }

  // Icons at slots 5-7. RECORD_ICON (slot 16) overflows HD44780's 8 slots;
  // load into slot 0 via allocateRecordIcon() when needed.
  void allocateIconChars() {
    beginCustomCharBatch();
    defineCustomChar(5, PLAY_ICON);
    defineCustomChar(6, STOP_ICON);
    defineCustomChar(7, LOOP_ICON);
    endCustomCharBatch();
  }

  // Load RECORD_ICON into slot 0 (overlaps BAR_EMPTY).
  void allocateRecordIcon() {
    beginCustomCharBatch();
    defineCustomChar(0, RECORD_ICON);
    endCustomCharBatch();
  }

  // Double-height segment chars at slots 0-3; shared with bar graph.
  // Call only when rendering double-height text.
  void allocateDoubleHeightChars() {
    beginCustomCharBatch();
    defineCustomChar(0, DH_TOP_LEFT);
    defineCustomChar(1, DH_TOP_RIGHT);
    defineCustomChar(2, DH_BOTTOM_LEFT);
    defineCustomChar(3, DH_BOTTOM_RIGHT);
    endCustomCharBatch();
  }

  // Render a bar graph: each column shows one of 5 fill levels (slots 0-4).
  void drawBarGraph(byte line, byte startCol, byte width, byte percent) {
    allocateBarChars();
    if (width == 0)
      return;
    byte filled_chars = map(percent, 0, 100, 0, width * 4);
    for (byte i = 0; i < width; i++) {
      byte fill_nibble = 0;
      if (filled_chars >= 4) {
        fill_nibble = 4; // BAR_FULL
        filled_chars -= 4;
      } else if (filled_chars >= 3) {
        fill_nibble = 3; // BAR_THREE_QUARTER
        filled_chars -= 3;
      } else if (filled_chars >= 2) {
        fill_nibble = 2; // BAR_HALF
        filled_chars -= 2;
      } else if (filled_chars >= 1) {
        fill_nibble = 1; // BAR_QUARTER
        filled_chars -= 1;
      } else {
        fill_nibble = 0; // BAR_EMPTY
      }
      lcdRef.setCursor(startCol + i, line);
      lcdRef.write(fill_nibble);
    }
  }

  // Render text in double-height using DH_* border segments.
  void drawDoubleHeight(byte line, const char *text, bool useFlash = false) {
    allocateDoubleHeightChars();
    // Flash support: toggle text visibility each frame.
    // Since this is a blocking render, flash is noted but not fully implemented here.
    if (useFlash) {
      // TODO: In a non-blocking context, alternate between rendering and clearing
      // to achieve a blinking effect (toggle every ~250ms).
    }
    byte rowTop = line * 2;
    byte rowBottom = line * 2 + 1;
    byte len = strlen(text);
    // Upper row: DH_TOP_LEFT + text + DH_TOP_RIGHT
    lcdRef.setCursor(0, rowTop);
    lcdRef.write((byte)0); // DH_TOP_LEFT
    for (byte i = 0; i < len && i < LCD_NB_COLUMNS - 2; i++) {
      lcdRef.write(text[i]);
    }
    lcdRef.write((byte)1); // DH_TOP_RIGHT
    // Lower row: DH_BOTTOM_LEFT + text + DH_BOTTOM_RIGHT
    lcdRef.setCursor(0, rowBottom);
    lcdRef.write((byte)2); // DH_BOTTOM_LEFT
    for (byte i = 0; i < len && i < LCD_NB_COLUMNS - 2; i++) {
      lcdRef.write(text[i]);
    }
    lcdRef.write((byte)3); // DH_BOTTOM_RIGHT
  }

  // Draw a status icon at (col, row).
  // iconType: 0=PLAY(5), 1=STOP(6), 2=LOOP(7), 3=RECORD(0)
  void drawIcon(byte col, byte row, byte iconType) {
    allocateIconChars();
    if (iconType == 3) {
      allocateRecordIcon();
    }
    lcdRef.setCursor(col, row);
    lcdRef.write(iconType == 3 ? 0 : 5 + iconType);
  }
};

#endif