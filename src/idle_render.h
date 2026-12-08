#ifndef IDLE_RENDER_H
#define IDLE_RENDER_H

// ============================================================
// IDLE RENDER — drawing only. Screen identity (nav state, base list index,
// menu active) comes from the UI context (UiContext.h); the nav machine and
// the encoder contract live in UiContext.cpp.
// ============================================================

#include "AppState.h"
#include "BankManager.h"
#include "Settings.h"
#include "SharedTypes.h"
#include "UiContext.h"
#include "display_utils.h"
#include <Arduino.h>
#include <LCDMenuLib2.h>
#include <LiquidCrystal.h>
#include <NervousSuperMother.h>
#include <ctype.h>

// Forward declaration
void load_sd_sample(long clipIndex);
void setPreviousMenuEncoder0(long value);

#ifndef DEVICE
#define DEVICE
inline NervousSuperMother *device = NervousSuperMother::getInstance();
#endif

extern LiquidCrystal lcd;
extern LCDMenuLib2 LCDML;

// Button 1 timing constants for double/long press detection (matching ButtonReader)
static const unsigned long IDLE_BTN_DOUBLE_MAX = 300;
static const unsigned long IDLE_BTN_SHORT_MIN = 30;
static const unsigned long IDLE_BTN_SHORT_MAX = 500;
static const unsigned long IDLE_BTN_LONG_TIME = 800;

// Dirty flag: renderIdleOverlay() skips ALL writes (CGRAM + LCD) when idle state
// hasn't changed since the last explicit idle_render() call. idle_render() sets
// this flag whenever the idle state changes (nav, selection, player index).
inline bool &idleRedrawFlag() {
  static bool needsRedraw = true;
  return needsRedraw;
}

// Forward declarations for spinner functions
inline void clipLoadSpinnerStart();
inline void clipLoadSpinnerStop();
inline void clipLoadSpinnerUpdate();

/**
 * Draw the idle main screen (2 lines, stable).
 * Line 1: -><bank name> or the base list
 * Line 2: <sample name> or the base list
 *
 * Text lives in columns 0-16. Column 17 row 1 holds the player number
 * (inverted when locked); the peak meter always occupies columns 18-19.
 * Scrollbar (col 0) and player number are drawn by renderIdleOverlay()
 * via the customDisplayRefresh callback.
 */
inline void idle_render() {
  if (ui().inMenu())
    return;

  idleRedrawFlag() = true;
  char line1[67];
  char line2[21];
  memset(line1, ' ', sizeof(line1) - 1);
  memset(line2, ' ', 20);
  line1[sizeof(line1) - 1] = '\0';
  line1[20] = '\0';
  line2[20] = '\0';

  bool selectingBank = ui().navState() == NAV_BANK_SELECT && banks().totalDirectories > 0;
  bool selectingSample = ui().navState() == NAV_SAMPLE_SELECT &&
                         banks().directoriesList[appState().numDirectory].numberFile > 0;
  bool selectingBase = ui().navState() == NAV_PLAYER_SELECT;
  bool selectingList = selectingBank || selectingSample || selectingBase;
  int itemCount = selectingBank
                    ? banks().totalDirectories
                    : (selectingSample ? banks().directoriesList[appState().numDirectory].numberFile
                                       : (selectingBase ? BASE_LIST_COUNT : 0));
  int selectedIndex = selectingBank
                        ? appState().numDirectory
                        : (selectingSample ? appState().numFile : ui().baseListIndex());
  int firstVisibleIndex = selectingList ? (selectedIndex / 2) * 2 : 0;

  if (selectingBase) {
    // Base-screen list: 2 rows, uppercase = selected, scrollbar at col 0
    for (byte row = 0; row < 2; row++) {
      int itemIndex = firstVisibleIndex + row;
      char *displayLine = row == 0 ? line1 : line2;
      if (itemIndex < BASE_LIST_COUNT) {
        const char *name = BASE_LIST_ITEMS[itemIndex];
        bool selected = itemIndex == ui().baseListIndex();
        size_t nameLength = strlen(name);
        if (nameLength > 16)
          nameLength = 16;
        for (size_t column = 0; column < nameLength; column++) {
          unsigned char character = (unsigned char)name[column];
          displayLine[column + 1] = selected ? (char)toupper(character) : (char)tolower(character);
        }
      }
    }
    line1[0] = ' ';
    line2[0] = ' ';
  } else if (selectingList) {
    for (byte row = 0; row < 2; row++) {
      int itemIndex = firstVisibleIndex + row;
      char *displayLine = row == 0 ? line1 : line2;

      if (itemIndex < itemCount) {
        const char *name =
          selectingBank ? banks().directoriesList[itemIndex].directory.c_str()
                        : banks().directoriesList[appState().numDirectory].files[itemIndex].c_str();
        bool selected = itemIndex == selectedIndex;
        size_t nameLength = strlen(name);
        size_t maxNameLength = 16;
        if (nameLength > maxNameLength)
          nameLength = maxNameLength;
        for (size_t column = 0; column < nameLength; column++) {
          unsigned char character = (unsigned char)name[column];
          displayLine[column + 1] = selected ? (char)toupper(character) : (char)tolower(character);
        }
      }
    }
    // Column 0 reserved for scrollbar (drawn by overlay) - leave as space
    line1[0] = ' ';
    line2[0] = ' ';
  } else {
    snprintf(line1, sizeof(line1), "->%s",
             banks().directoriesList[appState().numDirectory].directory.c_str());
    const char *sampleName = "";
    if (banks().editableBank[appState().playerIndex][0] != '\0') {
      const char *path = banks().editableBank[appState().playerIndex];
      const char *slash = strrchr(path, '/');
      sampleName = slash ? slash + 1 : path;
    }
    size_t nameLength = strlen(sampleName);
    if (nameLength > 17)
      nameLength = 17;
    memcpy(line2, sampleName, nameLength);
    // No scrollbar in default mode - text uses column 0
  }

  // Columns 17-19 reserved for overlay/meter: col 17 row 1 = player number
  // (drawn by overlay), cols 18-19 = peak meter
  line1[17] = line1[18] = line1[19] = ' ';
  line2[17] = line2[18] = line2[19] = ' ';

  NervousSuperMother::getInstance()->updateLine(1, line1);
  NervousSuperMother::getInstance()->updateLine(2, line2);
  NervousSuperMother::getInstance()->refreshDisplay(true);
}

/**
 * Draw idle screen overlay: scrollbar at col 0, player number at col 17 row 1.
 * Called from renderHardwareParameterOverlay() via customDisplayRefresh.
 * Peak meter owns CGRAM slots 4-7; scrollbar uses 0,1; inverted player
 * number uses slot 2 (menu bars may clobber it, so it is redefined on
 * every idle redraw).
 */
inline void renderIdleOverlay() {
  if (ui().inMenu())
    return;

  // Skip ALL writes when idle state hasn't changed since last idle_render().
  // This eliminates per-frame writeChar calls that cause LCD display flicker.
  if (!idleRedrawFlag())
    return;
  idleRedrawFlag() = false;

  bool selectingBank = ui().navState() == NAV_BANK_SELECT && banks().totalDirectories > 0;
  bool selectingSample = ui().navState() == NAV_SAMPLE_SELECT &&
                         banks().directoriesList[appState().numDirectory].numberFile > 0;
  bool selectingBase = ui().navState() == NAV_PLAYER_SELECT;
  bool selectingList = selectingBank || selectingSample || selectingBase;
  int itemCount = selectingBank
                    ? banks().totalDirectories
                    : (selectingSample ? banks().directoriesList[appState().numDirectory].numberFile
                                       : (selectingBase ? BASE_LIST_COUNT : 0));
  int selectedIndex = selectingBank
                        ? appState().numDirectory
                        : (selectingSample ? appState().numFile : ui().baseListIndex());

  // Scrollbar at column 0 in list selection modes (shared helper, slots 0,1);
  // in default mode col 0 is text, so only the thumb cache is reset
  if (selectingList && itemCount > 0) {
    drawLeftScrollbar(selectedIndex, itemCount);
  } else {
    drawLeftScrollbar(0, 0);
  }

  // Draw player number at column 17 row 1 (inverted when locked)
  bool playerLocked =
    (ui().navState() == NAV_BANK_SELECT || ui().navState() == NAV_SAMPLE_SELECT);
  if (playerLocked) {
    // Redefine on every idle redraw: menu bars share slot 2 and may have
    // clobbered the glyph since the last idle screen
    NervousSuperMother::getInstance()->defineCustomChar(2,
                                                        inverted_numbers[appState().playerIndex]);
    NervousSuperMother::getInstance()->writeChar(1, 17, (char)2);
  } else {
    NervousSuperMother::getInstance()->writeChar(1, 17, '0' + (appState().playerIndex + 1));
  }
}

// EXTMEM clip-load spinner state
static bool g_clipLoading = false;
static byte g_spinnerFrame = 0;
static elapsedMillis g_spinnerTimer;

/**
 * Start the clip-load spinner at col 17 row 1.
 */
inline void clipLoadSpinnerStart() {
  g_clipLoading = true;
  g_spinnerFrame = 0;
  g_spinnerTimer = 0;
}

/**
 * Stop the clip-load spinner and clear it.
 */
inline void clipLoadSpinnerStop() {
  g_clipLoading = false;
  lcd.setCursor(17, 1);
  lcd.print(' ');
  // Restore player number and idle screen
  idle_render();
}

/**
 * Update the clip-load spinner animation.
 * Call periodically from main loop or loading animation.
 */
inline void clipLoadSpinnerUpdate() {
  if (!g_clipLoading)
    return;
  if (g_spinnerTimer >= 100) {
    g_spinnerTimer = 0;
    char frames[] = {'|', '/', '-', '\\'};
    lcd.setCursor(17, 1);
    lcd.write(frames[g_spinnerFrame % 4]);
    g_spinnerFrame++;
  }
}

#endif
