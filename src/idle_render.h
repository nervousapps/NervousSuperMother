#ifndef IDLE_RENDER_H
#define IDLE_RENDER_H

#include "Settings.h"
#include "SharedTypes.h"
#include <Arduino.h>
#include <ctype.h>
#include <LCDMenuLib2.h>
#include <LiquidCrystal.h>
#include <NervousSuperMother.h>

extern byte inverted_numbers[8][8];

#ifndef DEVICE
#define DEVICE
extern NervousSuperMother *device;
#endif

extern LiquidCrystal lcd;
extern LCDMenuLib2 LCDML;

extern char editableBank[8][100];
extern long player_index;
extern int numDirectory;
extern int numFile;
extern EXTMEM Directories directoriesList[20];
extern int totalDirectories;
extern float nmmMasterVolume;
extern bool menuActive;
extern float player1Pan;
extern float player2Pan;
extern const char *sampleplayerBaseDir;
extern void load_sd_sample(long clipIndex);

/**
 * Idle screen navigation state machine (3 states).
 * Encoder 1 + Button 1 navigate: PLAYER_SELECT -> BANK_SELECT -> SAMPLE_SELECT
 */
enum IdleNavState : uint8_t { NAV_PLAYER_SELECT = 0, NAV_BANK_SELECT = 1, NAV_SAMPLE_SELECT = 2 };
extern IdleNavState idleNavState;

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
  if (menuActive)
    return;

  char line1[67];
  char line2[21];
  memset(line1, ' ', sizeof(line1) - 1);
  memset(line2, ' ', 20);
  line1[sizeof(line1) - 1] = '\0';
  line1[20] = '\0';
  line2[20] = '\0';

  bool selectingBank = idleNavState == NAV_BANK_SELECT && totalDirectories > 0;
  bool selectingSample = idleNavState == NAV_SAMPLE_SELECT &&
                         directoriesList[numDirectory].numberFile > 0;
  bool selectingList = selectingBank || selectingSample;
  int itemCount = selectingBank ? totalDirectories
                                : (selectingSample ? directoriesList[numDirectory].numberFile : 0);
  int selectedIndex = selectingBank ? numDirectory : numFile;
  int firstVisibleIndex = selectingList ? (selectedIndex / 2) * 2 : 0;

  if (selectingList) {
    for (byte row = 0; row < 2; row++) {
      int itemIndex = firstVisibleIndex + row;
      char *displayLine = row == 0 ? line1 : line2;

      if (itemIndex < itemCount) {
        const char *name = selectingBank ? directoriesList[itemIndex].directory.c_str()
                                         : directoriesList[numDirectory].files[itemIndex].c_str();
        bool selected = itemIndex == selectedIndex;
        size_t nameLength = strlen(name);
        size_t maxNameLength = 18;
        if (nameLength > maxNameLength)
          nameLength = maxNameLength;
        for (size_t column = 0; column < nameLength; column++) {
          unsigned char character = (unsigned char)name[column];
          displayLine[column + 1] = selected ? (char)toupper(character)
                                             : (char)tolower(character);
        }
      }
    }
  } else if (idleNavState == NAV_PLAYER_SELECT) {
    memcpy(line1, "select", 6);
    memcpy(line2, "a player    ", 8);
    line2[12] = (char)0x7E;
    line2[13] = (char)0x7E;
    line2[14] = (char)0x7E;
    line2[15] = (char)0x7E;
  } else {
    snprintf(line1, sizeof(line1), "->%s", directoriesList[numDirectory].directory.c_str());
    const char *sampleName = "";
    if (editableBank[player_index][0] != '\0') {
      const char *path = editableBank[player_index];
      const char *slash = strrchr(path, '/');
      sampleName = slash ? slash + 1 : path;
    }
    size_t nameLength = strlen(sampleName);
    if (nameLength > 18)
      nameLength = 18;
    memcpy(line2, sampleName, nameLength);
  }

  // Player number at col 19: inverted when locked, normal when selecting the player.
  bool playerLocked = (idleNavState == NAV_BANK_SELECT || idleNavState == NAV_SAMPLE_SELECT);
  if (playerLocked) {
    device->defineCustomChar(7, inverted_numbers[player_index]);
    line2[19] = (char)7;
  } else {
    line2[19] = '0' + (player_index + 1);
  }

  device->updateLine(1, line1);
  device->updateLine(2, line2);
  device->refreshDisplay(true);

  if (selectingList) {
    for (byte i = 0; i < 5; i++) {
      device->defineCustomChar(i, idleScrollBarChars[i]);
    }
    device->writeChar(0, 0, (char)0);
    device->writeChar(1, 0, (char)0);

    if (itemCount <= 1 || selectedIndex == 0) {
      device->writeChar(0, 0, (char)1);
    } else if (selectedIndex >= itemCount - 1) {
      device->writeChar(1, 0, (char)4);
    } else {
      uint8_t scrollPosition =
          (1.0f * 2 * 2 / (itemCount - 1)) * selectedIndex;
      device->writeChar(scrollPosition / 2, 0, (char)((scrollPosition % 2) + 1));
    }
  }
}

/**
 * Handle encoder 1 changes for the idle nav state machine.
 * @param delta +1 for CW, -1 for CCW
 */
inline void idleNavHandleEncoder(int8_t delta) {
  switch (idleNavState) {
  case NAV_PLAYER_SELECT:
    player_index = (player_index + delta + 8) % 8;
    break;
  case NAV_BANK_SELECT:
    if (totalDirectories > 0) {
      numDirectory = (numDirectory + delta + totalDirectories) % totalDirectories;
      numFile = 0;
    }
    break;
  case NAV_SAMPLE_SELECT:
    if (directoriesList[numDirectory].numberFile > 0) {
      numFile = (numFile + delta + directoriesList[numDirectory].numberFile) %
                directoriesList[numDirectory].numberFile;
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
  switch (idleNavState) {
  case NAV_PLAYER_SELECT:
    idleNavState = NAV_BANK_SELECT;
    if (totalDirectories > 0) {
      device->updateEncodeursMaxValue(1, totalDirectories - 1);
      device->updateEncodeursValue(1, numDirectory);
    }
    break;
  case NAV_BANK_SELECT:
    idleNavState = NAV_SAMPLE_SELECT;
    if (directoriesList[numDirectory].numberFile > 0) {
      device->updateEncodeursMaxValue(1, directoriesList[numDirectory].numberFile - 1);
      device->updateEncodeursValue(1, numFile);
    }
    break;
  case NAV_SAMPLE_SELECT:
    if (directoriesList[numDirectory].numberFile > 0) {
      snprintf(editableBank[player_index], sizeof(editableBank[player_index]), "%s%s/%s",
               sampleplayerBaseDir, directoriesList[numDirectory].directory.c_str(),
               directoriesList[numDirectory].files[numFile].c_str());
      if (player_index < 4) {
        load_sd_sample(player_index);
      }
      settings.getData().player_index = player_index;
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
  switch (idleNavState) {
  case NAV_SAMPLE_SELECT:
    idleNavState = NAV_BANK_SELECT;
    if (totalDirectories > 0) {
      device->updateEncodeursMaxValue(1, totalDirectories - 1);
      device->updateEncodeursValue(1, numDirectory);
    }
    break;
  case NAV_BANK_SELECT:
    idleNavState = NAV_PLAYER_SELECT;
    device->updateEncodeursMaxValue(1, 7);
    device->updateEncodeursValue(1, player_index);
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
  if (idleNavState == NAV_SAMPLE_SELECT || idleNavState == NAV_BANK_SELECT) {
    clipLoadSpinnerStop();
    idleNavState = NAV_PLAYER_SELECT;
    device->updateEncodeursMaxValue(1, 7);
    device->updateEncodeursValue(1, player_index);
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