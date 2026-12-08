#include "MenuInit.h"
#include "ControlMap.h"
#include "idle_render.h"
#include "menu/MenuCallbacks.h"
#include <hardware/HardwareControls.h>

LCDMenuLib2_menu LCDML_0(255, 0, 0, NULL, NULL);

#include "MenuDefinition.h"

LCDMenuLib2 LCDML(LCDML_0, _LCDML_DISP_rows, _LCDML_DISP_cols, lcdml_menu_display, lcdml_menu_clear,
                  lcdml_menu_control);

void lcdml_menu_display(void) {
  if (!appState().menuActive)
    return;

  bool menuUpdate = LCDML.DISP_checkMenuUpdate();
  bool cursorUpdate = LCDML.DISP_checkMenuCursorUpdate();
  if (!menuUpdate && !cursorUpdate)
    return;

  if (menuUpdate)
    LCDML.DISP_clear();

  // Reprint both rows on menu AND cursor updates: the selected row is shown
  // in uppercase, the scrollbar sits at col 0 (left), text uses cols 1-17
  // (cols 18-19 always show the peak meter).
  char content_text[_LCDML_DISP_cols + 1] = {};
  LCDMenuLib2_menu *tmp;
  uint8_t i = LCDML.MENU_getScroll();
  uint8_t maxi = _LCDML_DISP_rows + i;
  uint8_t n = 0;
  uint8_t selectedRow = LCDML.MENU_getCursorPos();

  if ((tmp = LCDML.MENU_getDisplayedObj()) != NULL) {
    do {
      if (tmp->checkCondition()) {
        if (tmp->checkType_menu() == true) {
          LCDML_getContent(content_text, tmp->getID());
          content_text[_LCDML_DISP_cols - 3] = '\0';
          if (n == selectedRow) {
            for (char *p = content_text; *p; p++)
              *p = (char)toupper((unsigned char)*p);
          }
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

  drawLeftScrollbar(LCDML.MENU_getCursorPosAbs(), LCDML.MENU_getChilds());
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

long getPreviousMenuEncoder0() {
  return previousMenuEncoder0;
}
void setPreviousMenuEncoder0(long value) {
  previousMenuEncoder0 = value;
}

// Wrap-aware diff for a rollover encoder clamped/wrapped at 0..maxVal
static long wrapDiff(long value, long previous, long maxVal) {
  long diff = value - previous;
  if (diff > (maxVal + 1) / 2) {
    diff -= maxVal + 1;
  } else if (diff < -(maxVal + 1) / 2) {
    diff += maxVal + 1;
  }
  return diff;
}

static void resetMenuEncoder0(void) {
  // Inside menus ENC2 (encoder 1) is the nav/edit encoder
  NervousSuperMother::getInstance()->updateEncodeursMaxValue(1, MENU_ENCODER_MAX);
  NervousSuperMother::getInstance()->updateEncodeursValue(1, 0);
  previousMenuEncoder0 = 0;
  menuEncoder0Editing = false;
  menuEditorFunction = _LCDML_NO_FUNC;
  // Sliders follow the user control map again (no page map active)
  appState().activePageFunction = 0;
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
  }
  // A mapping page overrides all 10 sliders while open; dispatchers read the
  // active map at call time, so only the active page id is swapped here
  appState().activePageFunction = UI_menuFunctionHasSliderRemap(functionId) ? functionId : 0;
}

// Exit the menu entirely: back to the base list (idle screen)
static void exitToBaseMenu(void) {
  appState().menuActive = false;
  resetMenuEncoder0();
  // ENC1 navigates the base list again, ENC2 keeps the idle state machine
  NervousSuperMother::getInstance()->updateEncodeursMaxValue(0, BASE_LIST_MAX);
  NervousSuperMother::getInstance()->updateEncodeursValue(0, appState().baseListIndex);
  previousMenuEncoder0 = appState().baseListIndex;
  syncIdleEncoder1();
  LCDML.OTHER_jumpToFunc(UI_func_main_screen);
  idle_render();
  applyCurrentControlMapping();
}

// Enter the menu at a specific element (submenu or FUNC) from the base list
static void openMenuJumpTo(uint8_t id) {
  NervousSuperMother::getInstance()->updateEncodeursMaxValue(1, MENU_ENCODER_MAX);
  NervousSuperMother::getInstance()->updateEncodeursValue(1, 0);
  previousMenuEncoder0 = 0;
  menuEncoder0Editing = false;
  menuEditorFunction = _LCDML_NO_FUNC;
  appState().activePageFunction = 0;
  appState().menuActive = true;
  LCDML.OTHER_jumpToID(id);
  applyCurrentControlMapping();
}

// Base list item activation (ENC1_SW on the idle screen)
static void activateBaseItem(void) {
  switch (appState().baseListIndex) {
  case 0:
    openMenuJumpTo(3); // Players
    break;
  case 1: // Samples -> legacy bank/file flow (NAV_BANK_SELECT / NAV_SAMPLE_SELECT)
    appState().idleNavState = NAV_BANK_SELECT;
    if (banks().totalDirectories > 0) {
      NervousSuperMother::getInstance()->updateEncodeursMaxValue(1, banks().totalDirectories - 1);
      NervousSuperMother::getInstance()->updateEncodeursValue(1, appState().numDirectory);
    }
    idle_render();
    break;
  case 2:
    openMenuJumpTo(21); // I2S input -> I2S2 volume page
    break;
  case 3:
    openMenuJumpTo(23); // USB input -> USB volume page
    break;
  case 4:
    openMenuJumpTo(15); // Reverb submenu
    break;
  case 5:
    openMenuJumpTo(28); // Slides -> control map customization
    break;
  case 6:
    openMenuJumpTo(0); // Patch
    break;
  case 7:
    openMenuJumpTo(26); // MIDI channel
    break;
  case 8:
    openMenuJumpTo(27); // Save settings
    break;
  default:
    break;
  }
}

// ENC1 (encoder 0): base-screen list navigation, only when no menu is open
static void menuEncoder0Changed(byte inputIndex, long value) {
  if (appState().menuActive || appState().idleNavState != NAV_PLAYER_SELECT)
    return;

  long diff = wrapDiff(value, previousMenuEncoder0, BASE_LIST_MAX);
  if (diff != 0) {
    appState().baseListIndex =
      constrain(appState().baseListIndex + (diff > 0 ? 1 : -1), 0, BASE_LIST_MAX);
    previousMenuEncoder0 = value;
    idle_render();
  }
}

// ENC2 (encoder 1): navigation/editing inside menus; idle nav state machine
// (player select / bank select / sample select) on the base screen
static void menuEncoder1Changed(byte inputIndex, long value) {
  appState().enc1Val = value;

  if (appState().menuActive) {
    uint8_t functionId = LCDML.FUNC_getID();
    if (functionId != _LCDML_NO_FUNC) {
      if (UI_menuFunctionHasPlayer(functionId)) {
        UI_menuSelectPlayer(constrain(value, 0, 7));
      } else {
        appState().enc0Val = value;
      }
      prepareMenuEditor(functionId);
      return;
    }

    if (menuEncoder0Editing) {
      resetMenuEncoder0();
    }

    long diff = wrapDiff(value, previousMenuEncoder0, MENU_ENCODER_MAX);
    if (diff > 0) {
      LCDML.BT_down();
    } else if (diff < 0) {
      LCDML.BT_up();
    }
    previousMenuEncoder0 = value;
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

// ENC1_SW double press inside a menu: same as single press (back to base)
static void menuButton0DoublePressed(byte inputIndex) {
  pendingButtonPress[0] = false;
  if (appState().menuActive) {
    exitToBaseMenu();
  }
}

static void menuButton1Pressed(byte inputIndex) {
  pendingButtonPress[1] = true;
  pendingButtonPressAt[1] = millis();
}

// ENC2_SW double press: up one menu level (in menu) / back one nav level (idle)
static void menuButton1DoublePressed(byte inputIndex) {
  pendingButtonPress[1] = false;
  if (appState().menuActive) {
    LCDML.BT_quit();
    resetMenuEncoder0();
  } else {
    idleNavHandleDoublePress();
  }
}

// ENC2_SW long press: exit to the base screen
static void menuButton1LongPressed(byte inputIndex) {
  pendingButtonPress[1] = false;
  pendingButtonPress[0] = false;
  if (!appState().menuActive) {
    idleNavHandleLongPress();
  }
  exitToBaseMenu();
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
      // ENC1_SW: enter highlighted base item / back to base from inside a menu
      if (appState().menuActive) {
        exitToBaseMenu();
      } else {
        activateBaseItem();
      }
    } else if (appState().menuActive) {
      // ENC2_SW: enter item / confirm inside menus
      LCDML.BT_enter();
    } else {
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
