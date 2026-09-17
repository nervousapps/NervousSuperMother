#ifndef DisplayDriver_h
#define DisplayDriver_h

#include <LiquidCrystal.h>
#include <string.h>

// Custom character definitions for progress bar.
// Guarded: Display.h already defines these when both headers are included together.
#ifndef PROGRESSBAR_CHARS_DEFINED
#define PROGRESSBAR_CHARS_DEFINED
byte START_DIV_0_OF_1[8] = {B01111, B11000, B10000, B10000,
                            B10000, B10000, B11000, B01111};
byte START_DIV_1_OF_1[8] = {B01111, B11000, B10011, B10111,
                            B10111, B10011, B11000, B01111};
byte DIV_0_OF_2[8] = {B11111, B00000, B00000, B00000,
                      B00000, B00000, B00000, B11111};
byte DIV_1_OF_2[8] = {B11111, B00000, B11000, B11000,
                      B11000, B11000, B00000, B11111};
byte DIV_2_OF_2[8] = {B11111, B00000, B11011, B11011,
                      B11011, B11011, B00000, B11111};
byte END_DIV_0_OF_1[8] = {B11110, B00011, B00001, B00001,
                          B00001, B00001, B00011, B11110};
byte END_DIV_1_OF_1[8] = {B11110, B00011, B11001, B11101,
                          B11101, B11001, B00011, B11110};
#endif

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
  CustomDisplayRefresh customDisplayRefresh;

public:
  DisplayDriver(LiquidCrystal &lcdRef)
    : lcdRef(lcdRef), displayBatched(false), customDisplayRefresh(nullptr) {
    memset(display_lines, 0, sizeof(display_lines));
    memset(previous_display_lines, 0, sizeof(previous_display_lines));
    scrollOffset[0] = 0;
    scrollOffset[1] = 0;
    scrollTickCounter = 0;
  }

  void setupLCD() {
    lcdRef.begin(LCD_NB_COLUMNS, 2);
    setup_progressbar(lcdRef);
  }

  void writeLineToLCD(byte lineIndex, byte lcdRow) {
    if (displayBatched)
      return;
    char rendered[LCD_NB_COLUMNS + 1];
    size_t len = strlen(display_lines[lineIndex]);
    if (len <= LCD_NB_COLUMNS) {
      // Short string — display and pad with spaces to clear old content
      for (byte i = 0; i < len; i++) {
        rendered[i] = display_lines[lineIndex][i];
      }
      for (byte i = len; i < LCD_NB_COLUMNS; i++) {
        rendered[i] = ' ';
      }
    } else {
      // Long string — render scrolling window starting at scrollOffset
      for (byte i = 0; i < LCD_NB_COLUMNS; i++) {
        byte pos = scrollOffset[lineIndex] + i;
        if (pos < len) {
          rendered[i] = display_lines[lineIndex][pos];
        } else {
          rendered[i] = ' ';
        }
      }
    }
    rendered[LCD_NB_COLUMNS] = '\0';
    lcdRef.setCursor(0, lcdRow);
    lcdRef.print(rendered);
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

  void drawStartingAnimation(const char *starting_message, int dly) {
    for (int i = 0; i < LCD_NB_COLUMNS; i++) {
      lcdRef.setCursor(i, 0);
      if (i < (int)strlen(starting_message)) {
        lcdRef.print(starting_message[i]);
      } else {
        lcdRef.print(" ");
      }
      lcdRef.setCursor(i, 1);
      lcdRef.print("=");
      if (i < LCD_NB_COLUMNS - 1) {
        lcdRef.setCursor(i + 1, 1);
        lcdRef.print(">");
      }
      delay(dly);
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
};

#endif
