#include "MenuInit.h"
#include "idle_render.h"
#include <hardware/HardwareControls.h>
#include "menu/MenuCallbacks.h"

LCDMenuLib2_menu LCDML_0(255, 0, 0, NULL, NULL);

#include "MenuDefinition.h"

// Scrollbar track: vertical bars only (slot 0)
static byte menuScrollBarTrack[8] = {B10001, B10001, B10001, B10001,
                                     B10001, B10001, B10001, B10001};

LCDMenuLib2 LCDML(LCDML_0, _LCDML_DISP_rows, _LCDML_DISP_cols, lcdml_menu_display, lcdml_menu_clear,
                  lcdml_menu_control);

void lcdml_menu_display(void) {
  if (!appState().menuActive)
    return;

  if (LCDML.DISP_checkMenuUpdate()) {
    LCDML.DISP_clear();
    char content_text[_LCDML_DISP_cols + 1] = {};
    LCDMenuLib2_menu *tmp;
    uint8_t i = LCDML.MENU_getScroll();
    uint8_t maxi = _LCDML_DISP_rows + i;
    uint8_t n = 0;

    if ((tmp = LCDML.MENU_getDisplayedObj()) != NULL) {
      do {
        if (tmp->checkCondition()) {
          if (tmp->checkType_menu() == true) {
            LCDML_getContent(content_text, tmp->getID());
            content_text[_LCDML_DISP_cols - 2] = '\0';
            lcd.setCursor(1, n);
            lcd.print(content_text);
          } else {
            if (tmp->checkType_dynParam()) {
              tmp->callback(n);
            }
          }
          i++;
          n++;
        }
      } while (((tmp = tmp->getSibling(1)) != NULL) && (i < maxi));
    }
  }

  if (LCDML.DISP_checkMenuCursorUpdate()) {
    uint8_t childCount = LCDML.MENU_getChilds();
    uint8_t n_max = (childCount >= _LCDML_DISP_rows) ? _LCDML_DISP_rows : childCount;

    for (uint8_t n = 0; n < n_max; n++) {
      lcd.setCursor(0, n);
      if (n == LCDML.MENU_getCursorPos()) {
        lcd.write(_LCDML_DISP_cfg_cursor);
      } else {
        lcd.write(' ');
      }

      if (_LCDML_DISP_cfg_scrollbar == 1) {
        lcd.setCursor(_LCDML_DISP_cols - 1, n);
        lcd.write(' ');
      }
    }

    if (_LCDML_DISP_cfg_scrollbar == 1 && childCount > n_max && n_max > 0) {
      // Load track character (vertical bars) into slot 0 — cached to avoid
      // rewriting CGRAM every frame (causes horizontal bar flicker)
      static bool menuTrackLoaded = false;
      static int8_t lastMenuThumbPixel = -1;
      if (!menuTrackLoaded) {
        lcd.createChar(0, menuScrollBarTrack);
        menuTrackLoaded = true;
      }

      // Compute thumb position in pixels (0-15 across 2 rows x 8px each)
      uint8_t cursorPositionAbs = LCDML.MENU_getCursorPosAbs();
      uint8_t thumbPixel = (15 * cursorPositionAbs) / (childCount - 1); // 0-15

      // Only rebuild thumb character if position changed (avoids CGRAM flicker)
      if (thumbPixel != (uint8_t)lastMenuThumbPixel) {
        lastMenuThumbPixel = (int8_t)thumbPixel;
        // Build thumb character: vertical bars with horizontal bar at thumbPixel
        byte thumbChar[8];
        uint8_t barRow = thumbPixel % 8; // 0-7 pixel position within 8-pixel char
        if (childCount > 20) {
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
        // Load thumb into slot 1
        lcd.createChar(1, thumbChar);
      }

      // Draw track on all visible rows
      for (uint8_t n = 0; n < n_max; n++) {
        lcd.setCursor(_LCDML_DISP_cols - 1, n);
        lcd.write((uint8_t)0);
      }

      // Draw thumb at computed row (thumbPixel / 8 = 0 or 1)
      uint8_t thumbRow = thumbPixel / 8;
      if (thumbRow >= n_max)
        thumbRow = n_max - 1;
      lcd.setCursor(_LCDML_DISP_cols - 1, thumbRow);
      lcd.write((uint8_t)1);
    }
  }
}

void lcdml_menu_clear(void) {
  lcd.clear();
}

static const long MENU_ENCODER_MAX = 127;
static long previousMenuEncoder0 = 0;
static bool menuEncoder0Editing = false;
static uint8_t menuEditorFunction = _LCDML_NO_FUNC;
static bool pendingButtonPress[2] = {false, false};
static unsigned long pendingButtonPressAt[2] = {0, 0};
static uint8_t savedMenuCursorID = 0;   // Persisted menu cursor position
static bool savedWasInFunction = false; // Whether we were in a function when exiting

long getPreviousMenuEncoder0() { return previousMenuEncoder0; }
void setPreviousMenuEncoder0(long value) { previousMenuEncoder0 = value; }

static void resetMenuEncoder0(void) {
  NervousSuperMother::getInstance()->updateEncodeursMaxValue(0, MENU_ENCODER_MAX);
  NervousSuperMother::getInstance()->updateEncodeursValue(0, 0);
  previousMenuEncoder0 = 0;
  menuEncoder0Editing = false;
  menuEditorFunction = _LCDML_NO_FUNC;
  restoreSlide1Default();
}

static void prepareMenuEditor(uint8_t functionId) {
  if (menuEncoder0Editing && menuEditorFunction == functionId)
    return;

  menuEncoder0Editing = true;
  menuEditorFunction = functionId;
  LCDML.FUNC_setLoopInterval(20);
  if (UI_menuFunctionHasPlayer(functionId)) {
    NervousSuperMother::getInstance()->updateEncodeursMaxValue(1, 7);
    NervousSuperMother::getInstance()->updateEncodeursValue(1, appState().playerIndex);
    UI_menuRefreshHardwareParameter(functionId);
  } else {
    NervousSuperMother::getInstance()->updateEncodeursMaxValue(1, 0);
    NervousSuperMother::getInstance()->updateEncodeursValue(1, 0);
  }
  if (UI_menuFunctionHasSliderRemap(functionId)) {
    remapSlide1ForMenuFunction(functionId);
  } else {
    restoreSlide1Default();
  }
}

static void openMenu(void) {
  NervousSuperMother::getInstance()->updateEncodeursMaxValue(0, MENU_ENCODER_MAX);
  NervousSuperMother::getInstance()->updateEncodeursValue(0, 0);
  NervousSuperMother::getInstance()->updateEncodeursMaxValue(1, 7);
  NervousSuperMother::getInstance()->updateEncodeursValue(1, appState().playerIndex);
  previousMenuEncoder0 = 0;
  menuEncoder0Editing = false;
  menuEditorFunction = _LCDML_NO_FUNC;
  if (savedMenuCursorID != 0 && savedMenuCursorID != _LCDML_NO_FUNC) {
    if (savedWasInFunction) {
      LCDML.OTHER_jumpToID(savedMenuCursorID);
    } else {
      LCDML.OTHER_setCursorToID(savedMenuCursorID);
    }
  } else {
    LCDML.OTHER_setCursorToID(LCDML.MENU_getChilds() > 0 ? LCDML.MENU_getElementIDFromCursorPos()
                                                         : 0);
  }
  appState().menuActive = true;
}

static void menuEncoder0Changed(byte inputIndex, long value) {
  appState().enc0Val = value;
  if (!appState().menuActive)
    return;

  uint8_t functionId = LCDML.FUNC_getID();
  if (functionId != _LCDML_NO_FUNC) {
    prepareMenuEditor(functionId);
    return;
  }

  if (menuEncoder0Editing) {
    resetMenuEncoder0();
  }

  long diff = value - previousMenuEncoder0;
  if (diff > (MENU_ENCODER_MAX + 1) / 2) {
    diff -= MENU_ENCODER_MAX + 1;
  } else if (diff < -(MENU_ENCODER_MAX + 1) / 2) {
    diff += MENU_ENCODER_MAX + 1;
  }

  if (diff > 0) {
    LCDML.BT_down();
  } else if (diff < 0) {
    LCDML.BT_up();
  }
  previousMenuEncoder0 = value;
}

static void menuEncoder1Changed(byte inputIndex, long value) {
  appState().enc1Val = value;
  if (appState().menuActive) {
    if (LCDML.FUNC_loop() && UI_menuFunctionHasPlayer(LCDML.FUNC_getID())) {
      UI_menuSelectPlayer(constrain(value, 0, 7));
    }
    return;
  }

  switch (appState().idleNavState) {
  case NAV_PLAYER_SELECT:
    if (appState().playerIndex != value) {
      appState().playerIndex = constrain(value, 0, 7);
      idle_render();
    }
    break;
  case NAV_BANK_SELECT:
    if (banks().totalDirectories > 0 && appState().numDirectory != value) {
      appState().numDirectory = constrain(value, 0, banks().totalDirectories - 1);
      appState().numFile = 0;
      idle_render();
    }
    break;
  case NAV_SAMPLE_SELECT:
    if (banks().directoriesList[appState().numDirectory].numberFile > 0 &&
        appState().numFile != value) {
      appState().numFile =
        constrain(value, 0, banks().directoriesList[appState().numDirectory].numberFile - 1);
      idle_render();
    }
    break;
  }
}

static void menuButton0Pressed(byte inputIndex) {
  pendingButtonPress[0] = true;
  pendingButtonPressAt[0] = millis();
}

static void menuButton0DoublePressed(byte inputIndex) {
  pendingButtonPress[0] = false;
  if (appState().menuActive) {
    LCDML.BT_quit();
    resetMenuEncoder0();
  }
}

static void menuButton1Pressed(byte inputIndex) {
  if (!appState().menuActive) {
    pendingButtonPress[1] = true;
    pendingButtonPressAt[1] = millis();
  }
}

static void menuButton1DoublePressed(byte inputIndex) {
  pendingButtonPress[1] = false;
  if (!appState().menuActive) {
    idleNavHandleDoublePress();
  }
}

static void menuButton1LongPressed(byte inputIndex) {
  pendingButtonPress[1] = false;
  pendingButtonPress[0] = false;
  if (!appState().menuActive) {
    idleNavHandleLongPress();
  }
  // Save current menu cursor position and whether we were in a function
  savedMenuCursorID = LCDML.MENU_getElementIDFromCursorPos();
  savedWasInFunction = LCDML.FUNC_loop();
  appState().menuActive = false;
  resetMenuEncoder0();
  NervousSuperMother::getInstance()->updateEncodeursMaxValue(1, 7);
  NervousSuperMother::getInstance()->updateEncodeursValue(1, appState().playerIndex);
  LCDML.OTHER_jumpToFunc(UI_func_main_screen);
  idle_render();
}

void lcdml_menu_control(void) {
  LCDML.BT_setup();
  if (appState().menuActive && LCDML.FUNC_loop()) {
    prepareMenuEditor(LCDML.FUNC_getID());
  }
  if (appState().menuActive && !LCDML.FUNC_loop() && menuEncoder0Editing) {
    resetMenuEncoder0();
  }

  for (byte button = 0; button < 2; button++) {
    if (!pendingButtonPress[button] ||
        millis() - pendingButtonPressAt[button] <= IDLE_BTN_DOUBLE_MAX) {
      continue;
    }

    pendingButtonPress[button] = false;
    if (button == 0) {
      if (appState().menuActive) {
        LCDML.BT_enter();
        // Do not reset encoder here - let menuEncoder0Changed track cursor naturally
        // resetMenuEncoder0() is called on double-click (BT_quit) and function exit
      } else {
        openMenu();
      }
    } else if (!appState().menuActive) {
      idleNavHandleShortPress();
    }
  }
}

void initLCDMenu(void) {
  LCDML_setup(_LCDML_DISP_cnt);
  LCDML.MENU_enRollover();
  LCDML.MENU_enScroll();
  NervousSuperMother::getInstance()->setHandlePress(0, menuButton0Pressed);
  NervousSuperMother::getInstance()->setHandleDoublePress(0, menuButton0DoublePressed);
  NervousSuperMother::getInstance()->setHandlePress(1, menuButton1Pressed);
  NervousSuperMother::getInstance()->setHandleDoublePress(1, menuButton1DoublePressed);
  NervousSuperMother::getInstance()->setHandleLongPress(1, menuButton1LongPressed);
  NervousSuperMother::getInstance()->setHandleEncoderChange(0, menuEncoder0Changed);
  NervousSuperMother::getInstance()->setHandleEncoderChange(1, menuEncoder1Changed);
}
