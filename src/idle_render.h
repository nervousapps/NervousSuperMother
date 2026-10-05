#ifndef IDLE_RENDER_H
#define IDLE_RENDER_H

#include "Settings.h"
#include "SharedTypes.h"
#include "AppState.h"
#include "BankManager.h"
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

static byte idleScrollBarChars[5][8] = {
  {B10001, B10001, B10001, B10001, B10001, B10001, B10001, B10001},
  {B11111, B11111, B10001, B10001, B10001, B10001, B10001, B10001},
  {B10001, B10001, B11111, B11111, B10001, B10001, B10001, B10001},
  {B10001, B10001, B10001, B10001, B11111, B11111, B10001, B10001},
  {B10001, B10001, B10001, B10001, B10001, B10001, B11111, B11111}};

// Forward declarations for spinner functions
inline void clipLoadSpinnerStart();
inline void clipLoadSpinnerStop();
inline void clipLoadSpinnerUpdate();

/**
 * Draw the idle main screen (2 lines, stable).
 * Called from main.cpp loop() when no LCDML menu is active.
 * Line 1: -><bank name>
 * Line 2: <sample name>                <player number>
 */
inline void idle_render() {
  if (appState().menuActive)
    return;

  char line1[67];
  char line2[21];
  memset(line1, ' ', sizeof(line1) - 1);
  memset(line2, ' ', 20);
  line1[sizeof(line1) - 1] = '\0';
  line1[20] = '\0';
  line2[20] = '\0';

  bool selectingBank = appState().idleNavState == NAV_BANK_SELECT && banks().totalDirectories > 0;
  bool selectingSample =
    appState().idleNavState == NAV_SAMPLE_SELECT && banks().directoriesList[appState().numDirectory].numberFile > 0;
  bool selectingList = selectingBank || selectingSample;
  int itemCount = selectingBank ? banks().totalDirectories
                                : (selectingSample ? banks().directoriesList[appState().numDirectory].numberFile : 0);
  int selectedIndex = selectingBank ? appState().numDirectory : appState().numFile;
  int firstVisibleIndex = selectingList ? (selectedIndex / 2) * 2 : 0;

  if (selectingList) {
    for (byte row = 0; row < 2; row++) {
      int itemIndex = firstVisibleIndex + row;
      char *displayLine = row == 0 ? line1 : line2;

      if (itemIndex < itemCount) {
        const char *name = selectingBank ? banks().directoriesList[itemIndex].directory.c_str()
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
  } else if (appState().idleNavState == NAV_PLAYER_SELECT) {
    memcpy(line1, "select", 6);
    memcpy(line2, "a player    ", 8);
    line2[12] = (char)0x7E;
    line2[13] = (char)0x7E;
    line2[14] = (char)0x7E;
    line2[15] = (char)0x7E;
  } else {
    snprintf(line1, sizeof(line1), "->%s", banks().directoriesList[appState().numDirectory].directory.c_str());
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
  }

  // Player number at col 19: inverted when locked, normal when selecting the player.
  bool playerLocked = (appState().idleNavState == NAV_BANK_SELECT || appState().idleNavState == NAV_SAMPLE_SELECT);
  if (playerLocked) {
    NervousSuperMother::getInstance()->defineCustomChar(7, inverted_numbers[appState().playerIndex]);
    line2[19] = (char)7;
  } else {
    line2[19] = '0' + (appState().playerIndex + 1);
  }

  NervousSuperMother::getInstance()->updateLine(1, line1);
  NervousSuperMother::getInstance()->updateLine(2, line2);
  NervousSuperMother::getInstance()->refreshDisplay(true);

  if (selectingList) {
    for (byte i = 0; i < 5; i++) {
      NervousSuperMother::getInstance()->defineCustomChar(i, idleScrollBarChars[i]);
    }
    NervousSuperMother::getInstance()->writeChar(0, 0, (char)0);
    NervousSuperMother::getInstance()->writeChar(1, 0, (char)0);

    if (itemCount <= 1 || selectedIndex == 0) {
      NervousSuperMother::getInstance()->writeChar(0, 0, (char)1);
    } else if (selectedIndex >= itemCount - 1) {
      NervousSuperMother::getInstance()->writeChar(1, 0, (char)4);
    } else {
      uint8_t scrollPosition = (1.0f * 2 * 2 / (itemCount - 1)) * selectedIndex;
      NervousSuperMother::getInstance()->writeChar(scrollPosition / 2, 0, (char)((scrollPosition % 2) + 1));
    }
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
      appState().numDirectory = (appState().numDirectory + delta + banks().totalDirectories) % banks().totalDirectories;
      appState().numFile = 0;
    }
    break;
  case NAV_SAMPLE_SELECT:
    if (banks().directoriesList[appState().numDirectory].numberFile > 0) {
      appState().numFile = (appState().numFile + delta + banks().directoriesList[appState().numDirectory].numberFile) %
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
      NervousSuperMother::getInstance()->updateEncodeursMaxValue(1, banks().directoriesList[appState().numDirectory].numberFile - 1);
      NervousSuperMother::getInstance()->updateEncodeursValue(1, appState().numFile);
    }
    break;
  case NAV_SAMPLE_SELECT:
    if (banks().directoriesList[appState().numDirectory].numberFile > 0) {
      snprintf(banks().editableBank[appState().playerIndex], sizeof(banks().editableBank[appState().playerIndex]), "%s%s/%s",
               banks().sampleplayerBaseDir, banks().directoriesList[appState().numDirectory].directory.c_str(),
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