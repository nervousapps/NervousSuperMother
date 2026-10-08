#ifndef IDLE_RENDER_H
#define IDLE_RENDER_H

#include "AppState.h"
#include "BankManager.h"
#include "Settings.h"
#include "SharedTypes.h"
#include "display_utils.h"
#include <Arduino.h>
#include <LCDMenuLib2.h>
#include <LiquidCrystal.h>
#include <NervousSuperMother.h>
#include <ctype.h>

// Forward declaration
void load_sd_sample(long clipIndex);

#ifndef DEVICE
#define DEVICE
inline NervousSuperMother *device = NervousSuperMother::getInstance();
#endif

extern LiquidCrystal lcd;
extern LCDMenuLib2 LCDML;

// Button 1 timing constants for double/long press detection (matching ButtonReader)
static const unsigned long IDLE_BTN_DOUBLE_MAX = 400;
static const unsigned long IDLE_BTN_SHORT_MIN = 150;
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
 * Sync encoder 1 max value and current value to the idle nav state.
 * Called from idle_render() to ensure the encoder is correctly configured
 * when returning from the parameters menu (where encoder max was set to 127).
 */
inline void syncIdleEncoder1() {
  bool selectingBank = appState().idleNavState == NAV_BANK_SELECT && banks().totalDirectories > 0;
  bool selectingSample = appState().idleNavState == NAV_SAMPLE_SELECT &&
                         banks().directoriesList[appState().numDirectory].numberFile > 0;

  if (selectingBank) {
    NervousSuperMother::getInstance()->updateEncodeursMaxValue(1, banks().totalDirectories - 1);
    NervousSuperMother::getInstance()->updateEncodeursValue(1, appState().numDirectory);
  } else if (selectingSample) {
    NervousSuperMother::getInstance()->updateEncodeursMaxValue(
      1, banks().directoriesList[appState().numDirectory].numberFile - 1);
    NervousSuperMother::getInstance()->updateEncodeursValue(1, appState().numFile);
  } else {
    NervousSuperMother::getInstance()->updateEncodeursMaxValue(1, 7);
    NervousSuperMother::getInstance()->updateEncodeursValue(1, appState().playerIndex);
  }
}

/**
 * Draw the idle main screen (2 lines, stable).
 * Called from main.cpp loop() when no LCDML menu is active.
 * Line 1: -><bank name>
 * Line 2: <sample name>                <player number>
 *
 * Scrollbar (col 0) and inverted player number (col 19) are drawn by
 * renderIdleOverlay() via customDisplayRefresh callback to avoid CGRAM
 * conflicts with peak meter (slots 2,3,5,6) and bar graph (slots 0-4).
 */
inline void idle_render() {
  if (appState().menuActive)
    return;

  idleRedrawFlag() = true;
  syncIdleEncoder1();
  char line1[67];
  char line2[21];
  memset(line1, ' ', sizeof(line1) - 1);
  memset(line2, ' ', 20);
  line1[sizeof(line1) - 1] = '\0';
  line1[20] = '\0';
  line2[20] = '\0';

  bool selectingBank = appState().idleNavState == NAV_BANK_SELECT && banks().totalDirectories > 0;
  bool selectingSample = appState().idleNavState == NAV_SAMPLE_SELECT &&
                         banks().directoriesList[appState().numDirectory].numberFile > 0;
  bool selectingList = selectingBank || selectingSample;
  int itemCount =
    selectingBank
      ? banks().totalDirectories
      : (selectingSample ? banks().directoriesList[appState().numDirectory].numberFile : 0);
  int selectedIndex = selectingBank ? appState().numDirectory : appState().numFile;
  int firstVisibleIndex = selectingList ? (selectedIndex / 2) * 2 : 0;

  if (selectingList) {
    for (byte row = 0; row < 2; row++) {
      int itemIndex = firstVisibleIndex + row;
      char *displayLine = row == 0 ? line1 : line2;

      if (itemIndex < itemCount) {
        const char *name =
          selectingBank ? banks().directoriesList[itemIndex].directory.c_str()
                        : banks().directoriesList[appState().numDirectory].files[itemIndex].c_str();
        bool selected = itemIndex == selectedIndex;
        size_t nameLength = strlen(name);
        size_t maxNameLength = 18;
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
  } else if (appState().idleNavState == NAV_PLAYER_SELECT) {
    memcpy(line1, "select", 6);
    memcpy(line2, "a player    ", 8);
    line2[12] = (char)0x7E;
    line2[13] = (char)0x7E;
    line2[14] = (char)0x7E;
    line2[15] = (char)0x7E;
    // No scrollbar in PLAYER_SELECT - text uses column 0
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
    if (nameLength > 18)
      nameLength = 18;
    memcpy(line2, sampleName, nameLength);
    // No scrollbar in default mode - text uses column 0
  }

  // Column 19 reserved for player number (drawn by overlay) - leave as space
  line1[19] = ' ';
  line2[19] = ' ';

  NervousSuperMother::getInstance()->updateLine(1, line1);
  NervousSuperMother::getInstance()->updateLine(2, line2);
  NervousSuperMother::getInstance()->refreshDisplay(true);

  // Restore bar graph characters (slots 0-4) for peak meter / bar graph use after refresh
  NervousSuperMother::getInstance()->allocateBarChars();
}

/**
 * Draw idle screen overlay: scrollbar at col 0, player number at col 19.
 * Called from renderHardwareParameterOverlay() via customDisplayRefresh.
 * This runs AFTER peak meter, so we can safely load our CGRAM chars.
 */
inline void renderIdleOverlay() {
  if (appState().menuActive)
    return;

  // Skip ALL writes when idle state hasn't changed since last idle_render().
  // This eliminates per-frame writeChar calls that cause LCD display flicker.
  if (!idleRedrawFlag())
    return;
  idleRedrawFlag() = false;

  bool selectingBank = appState().idleNavState == NAV_BANK_SELECT && banks().totalDirectories > 0;
  bool selectingSample = appState().idleNavState == NAV_SAMPLE_SELECT &&
                         banks().directoriesList[appState().numDirectory].numberFile > 0;
  bool selectingList = selectingBank || selectingSample;
  int itemCount =
    selectingBank
      ? banks().totalDirectories
      : (selectingSample ? banks().directoriesList[appState().numDirectory].numberFile : 0);
  int selectedIndex = selectingBank ? appState().numDirectory : appState().numFile;

  // CGRAM/LCD write caching for scrollbar overlay — all static, shared across
  // calls and translation units (inline function with static locals).
  static byte scrollbarTrack[8] = {B10001, B10001, B10001, B10001, B10001, B10001, B10001, B10001};
  static bool idleTrackLoaded = false;
  static int8_t lastIdleThumbPixel = -1;
  static bool lastIdleLargeList = false;
  static int8_t lastPlayerIndex = -1;

  // Draw scrollbar at column 0 if in list selection mode
  // Uses 2 CGRAM slots: slot 0 = track (vertical bars), slot 1 = dynamic thumb
  // Thumb has horizontal bar at computed position within 8-pixel character
  if (selectingList && itemCount > 0) {
    // Load track character (vertical bars) into slot 0 — cached to avoid
    // rewriting CGRAM every frame (causes horizontal bar flicker)
    if (!idleTrackLoaded) {
      NervousSuperMother::getInstance()->defineCustomChar(0, scrollbarTrack);
      idleTrackLoaded = true;
    }

    // Compute thumb pixel position (0-15 across 2 rows x 8 pixels)
    uint8_t thumbPixel;
    if (itemCount <= 1) {
      thumbPixel = 0;
    } else {
      thumbPixel = (15 * selectedIndex) / (itemCount - 1); // 0-15
    }

    // Only rebuild thumb character if position OR bar style changed (avoids CGRAM flicker)
    bool largeList = itemCount > 20;
    if (thumbPixel != (uint8_t)lastIdleThumbPixel || largeList != lastIdleLargeList) {
      lastIdleThumbPixel = (int8_t)thumbPixel;
      lastIdleLargeList = largeList;
      // Build thumb character: vertical bars with horizontal bar at thumbPixel
      byte thumbChar[8];
      uint8_t barRow = thumbPixel % 8; // 0-7 pixel position within 8-pixel char
      if (itemCount > 20) {
        // 1-pixel bar for large lists (more precise positioning)
        for (uint8_t row = 0; row < 8; row++) {
          thumbChar[row] = (row == barRow) ? B11111 : B10001;
        }
      } else {
        // 2-pixel bar for small lists (more visible thumb)
        if (barRow > 6)
          barRow = 6;
        for (uint8_t row = 0; row < 8; row++) {
          thumbChar[row] = (row == barRow || row == barRow + 1) ? B11111 : B10001;
        }
      }
      NervousSuperMother::getInstance()->defineCustomChar(1, thumbChar);
    }

    // Draw track on both rows
    NervousSuperMother::getInstance()->writeChar(0, 0, (char)0);
    NervousSuperMother::getInstance()->writeChar(1, 0, (char)0);

    // Draw thumb at computed row (thumbPixel / 8 = 0 or 1)
    uint8_t thumbRow = thumbPixel / 8;
    NervousSuperMother::getInstance()->writeChar(thumbRow, 0, (char)1);
  } else {
    // Scrollbar not drawn — reset thumb cache so it reloads next time
    lastIdleThumbPixel = -1;
    lastIdleLargeList = false;
  }

  // Draw player number at column 19 (inverted when locked)
  bool playerLocked =
    (appState().idleNavState == NAV_BANK_SELECT || appState().idleNavState == NAV_SAMPLE_SELECT);
  if (playerLocked) {
    // Only rewrite CGRAM slot 7 when player index changes (avoids flicker)
    if ((int8_t)appState().playerIndex != lastPlayerIndex) {
      lastPlayerIndex = (int8_t)appState().playerIndex;
      NervousSuperMother::getInstance()->defineCustomChar(7,
                                                          inverted_numbers[appState().playerIndex]);
    }
    NervousSuperMother::getInstance()->writeChar(1, 19, (char)7);
  } else {
    NervousSuperMother::getInstance()->writeChar(1, 19, '0' + (appState().playerIndex + 1));
  }
}

/**
 * Handle encoder 1 changes for the idle nav state machine.
 * @param delta +1 for CW, -1 for CCW
 */
inline void idleNavHandleEncoder(int8_t delta) {
  switch (appState().idleNavState) {
  case NAV_PLAYER_SELECT:
    appState().playerIndex = (appState().playerIndex + delta + 8) % 8;
    break;
  case NAV_BANK_SELECT:
    if (banks().totalDirectories > 0) {
      appState().numDirectory =
        (appState().numDirectory + delta + banks().totalDirectories) % banks().totalDirectories;
      appState().numFile = 0;
    }
    break;
  case NAV_SAMPLE_SELECT:
    if (banks().directoriesList[appState().numDirectory].numberFile > 0) {
      appState().numFile =
        (appState().numFile + delta + banks().directoriesList[appState().numDirectory].numberFile) %
        banks().directoriesList[appState().numDirectory].numberFile;
    }
    break;
  }
  idle_render();
}

/**
 * Handle short press (click) on button 1.
 * PLAYER_SELECT: lock player -> BANK_SELECT
 * BANK_SELECT: lock bank -> SAMPLE_SELECT
 * SAMPLE_SELECT: load sample to locked player
 */
inline void idleNavHandleShortPress() {
  switch (appState().idleNavState) {
  case NAV_PLAYER_SELECT:
    appState().idleNavState = NAV_BANK_SELECT;
    if (banks().totalDirectories > 0) {
      NervousSuperMother::getInstance()->updateEncodeursMaxValue(1, banks().totalDirectories - 1);
      NervousSuperMother::getInstance()->updateEncodeursValue(1, appState().numDirectory);
    }
    break;
  case NAV_BANK_SELECT:
    appState().idleNavState = NAV_SAMPLE_SELECT;
    if (banks().directoriesList[appState().numDirectory].numberFile > 0) {
      NervousSuperMother::getInstance()->updateEncodeursMaxValue(
        1, banks().directoriesList[appState().numDirectory].numberFile - 1);
      NervousSuperMother::getInstance()->updateEncodeursValue(1, appState().numFile);
    }
    break;
  case NAV_SAMPLE_SELECT:
    if (banks().directoriesList[appState().numDirectory].numberFile > 0) {
      snprintf(banks().editableBank[appState().playerIndex],
               sizeof(banks().editableBank[appState().playerIndex]), "%s%s/%s",
               banks().sampleplayerBaseDir,
               banks().directoriesList[appState().numDirectory].directory.c_str(),
               banks().directoriesList[appState().numDirectory].files[appState().numFile].c_str());
      if (appState().playerIndex < 4) {
        load_sd_sample(appState().playerIndex);
      }
      settings.getData().player_index = appState().playerIndex;
      settings.save();
    }
    // Stay in SAMPLE_SELECT - bank and player remain locked
    idle_render();
    break;
  }
  idle_render();
}

/**
 * Handle double press on button 1.
 * Goes back one level in the nav hierarchy:
 * SAMPLE_SELECT -> BANK_SELECT (unselect sample)
 * BANK_SELECT -> PLAYER_SELECT (unselect bank)
 * PLAYER_SELECT -> no action
 */
inline void idleNavHandleDoublePress() {
  clipLoadSpinnerStop();
  switch (appState().idleNavState) {
  case NAV_SAMPLE_SELECT:
    appState().idleNavState = NAV_BANK_SELECT;
    if (banks().totalDirectories > 0) {
      NervousSuperMother::getInstance()->updateEncodeursMaxValue(1, banks().totalDirectories - 1);
      NervousSuperMother::getInstance()->updateEncodeursValue(1, appState().numDirectory);
    }
    break;
  case NAV_BANK_SELECT:
    appState().idleNavState = NAV_PLAYER_SELECT;
    NervousSuperMother::getInstance()->updateEncodeursMaxValue(1, 7);
    NervousSuperMother::getInstance()->updateEncodeursValue(1, appState().playerIndex);
    break;
  case NAV_PLAYER_SELECT:
  default:
    break;
  }
  idle_render();
}

/**
 * Handle long press on button 1.
 * Unlocks player and returns to PLAYER_SELECT from any locked state.
 */
inline void idleNavHandleLongPress() {
  if (appState().idleNavState == NAV_SAMPLE_SELECT || appState().idleNavState == NAV_BANK_SELECT) {
    clipLoadSpinnerStop();
    appState().idleNavState = NAV_PLAYER_SELECT;
    NervousSuperMother::getInstance()->updateEncodeursMaxValue(1, 7);
    NervousSuperMother::getInstance()->updateEncodeursValue(1, appState().playerIndex);
    idle_render();
  }
}

// EXTMEM clip-load spinner state
static bool g_clipLoading = false;
static byte g_spinnerFrame = 0;
static elapsedMillis g_spinnerTimer;

/**
 * Start the clip-load spinner at col 19 row 2.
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
  lcd.setCursor(19, 1);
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
    lcd.setCursor(19, 1);
    lcd.write(frames[g_spinnerFrame % 4]);
    g_spinnerFrame++;
  }
}

#endif