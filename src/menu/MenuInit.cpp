#include "MenuInit.h"
#include "idle_render.h"
#include <hardware/HardwareControls.h>

LCDMenuLib2_menu LCDML_0(255, 0, 0, NULL, NULL);

#include "MenuDefinition.h"

static byte menuScrollBarChars[5][8] = {
  {B10001, B10001, B10001, B10001, B10001, B10001, B10001, B10001},
  {B11111, B11111, B10001, B10001, B10001, B10001, B10001, B10001},
  {B10001, B10001, B11111, B11111, B10001, B10001, B10001, B10001},
  {B10001, B10001, B10001, B10001, B11111, B11111, B10001, B10001},
  {B10001, B10001, B10001, B10001, B10001, B10001, B11111, B11111}};

LCDMenuLib2 LCDML(LCDML_0, _LCDML_DISP_rows, _LCDML_DISP_cols, lcdml_menu_display, lcdml_menu_clear,
                  lcdml_menu_control);

void lcdml_menu_display(void) {
  if (!menuActive)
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
      for (uint8_t i = 0; i < 5; i++) {
        lcd.createChar(i, menuScrollBarChars[i]);
      }

      for (uint8_t n = 0; n < n_max; n++) {
        lcd.setCursor(_LCDML_DISP_cols - 1, n);
        lcd.write((uint8_t)0);
      }

      uint8_t cursorPositionAbs = LCDML.MENU_getCursorPosAbs();
      if (cursorPositionAbs == 0) {
        lcd.setCursor(_LCDML_DISP_cols - 1, 0);
        lcd.write((uint8_t)1);
      } else if (cursorPositionAbs >= childCount - 1) {
        lcd.setCursor(_LCDML_DISP_cols - 1, n_max - 1);
        lcd.write((uint8_t)4);
      } else {
        uint8_t scrollPosition =
          (1.0f * n_max * _LCDML_DISP_rows / (childCount - 1)) * cursorPositionAbs;
        lcd.setCursor(_LCDML_DISP_cols - 1, scrollPosition / n_max);
        lcd.write((uint8_t)(scrollPosition % n_max) + 1);
      }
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

static void resetMenuEncoder0(void) {
  device->updateEncodeursMaxValue(0, MENU_ENCODER_MAX);
  device->updateEncodeursValue(0, 0);
  previousMenuEncoder0 = 0;
  menuEncoder0Editing = false;
  menuEditorFunction = _LCDML_NO_FUNC;
}

static void prepareMenuEditor(uint8_t functionId) {
  if (menuEncoder0Editing && menuEditorFunction == functionId)
    return;

  menuEncoder0Editing = true;
  menuEditorFunction = functionId;
  LCDML.FUNC_setLoopInterval(20);
  if (UI_menuFunctionHasPlayer(functionId)) {
    device->updateEncodeursMaxValue(1, 7);
    device->updateEncodeursValue(1, player_index);
  } else {
    device->updateEncodeursMaxValue(1, 0);
    device->updateEncodeursValue(1, 0);
  }
}

static void openMenu(void) {
  device->updateEncodeursMaxValue(0, MENU_ENCODER_MAX);
  device->updateEncodeursValue(0, 0);
  device->updateEncodeursMaxValue(1, 7);
  device->updateEncodeursValue(1, player_index);
  previousMenuEncoder0 = 0;
  menuEncoder0Editing = false;
  menuEditorFunction = _LCDML_NO_FUNC;
  LCDML.OTHER_setCursorToID(LCDML.MENU_getChilds() > 0 ? LCDML.MENU_getElementIDFromCursorPos()
                                                       : 0);
  menuActive = true;
}

static void menuEncoder0Changed(byte inputIndex, long value) {
  nmmEnc0Val = value;
  if (!menuActive)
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
  nmmEnc1Val = value;
  if (menuActive) {
    if (LCDML.FUNC_loop() && UI_menuFunctionHasPlayer(LCDML.FUNC_getID())) {
      UI_menuSelectPlayer(constrain(value, 0, 7));
    }
    return;
  }

  switch (idleNavState) {
  case NAV_PLAYER_SELECT:
    if (player_index != value) {
      player_index = constrain(value, 0, 7);
      idle_render();
    }
    break;
  case NAV_BANK_SELECT:
    if (totalDirectories > 0 && numDirectory != value) {
      numDirectory = constrain(value, 0, totalDirectories - 1);
      numFile = 0;
      idle_render();
    }
    break;
  case NAV_SAMPLE_SELECT:
    if (directoriesList[numDirectory].numberFile > 0 && numFile != value) {
      numFile = constrain(value, 0, directoriesList[numDirectory].numberFile - 1);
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
  if (menuActive) {
    LCDML.BT_quit();
    resetMenuEncoder0();
  }
}

static void menuButton1Pressed(byte inputIndex) {
  if (!menuActive) {
    pendingButtonPress[1] = true;
    pendingButtonPressAt[1] = millis();
  }
}

static void menuButton1DoublePressed(byte inputIndex) {
  pendingButtonPress[1] = false;
  if (!menuActive) {
    idleNavHandleDoublePress();
  }
}

static void menuButton1LongPressed(byte inputIndex) {
  pendingButtonPress[1] = false;
  pendingButtonPress[0] = false;
  if (!menuActive) {
    idleNavHandleLongPress();
  }
  menuActive = false;
  resetMenuEncoder0();
  device->updateEncodeursMaxValue(1, 7);
  device->updateEncodeursValue(1, player_index);
  LCDML.OTHER_jumpToFunc(UI_func_main_screen);
  idle_render();
}

void lcdml_menu_control(void) {
  LCDML.BT_setup();
  if (menuActive && LCDML.FUNC_loop()) {
    prepareMenuEditor(LCDML.FUNC_getID());
  }
  if (menuActive && !LCDML.FUNC_loop() && menuEncoder0Editing) {
    resetMenuEncoder0();
  }

  for (byte button = 0; button < 2; button++) {
    if (!pendingButtonPress[button] ||
        millis() - pendingButtonPressAt[button] <= IDLE_BTN_DOUBLE_MAX) {
      continue;
    }

    pendingButtonPress[button] = false;
    if (button == 0) {
      if (menuActive) {
        LCDML.BT_enter();
        resetMenuEncoder0();
      } else {
        openMenu();
      }
    } else if (!menuActive) {
      idleNavHandleShortPress();
    }
  }
}

void initLCDMenu(void) {
  LCDML_setup(_LCDML_DISP_cnt);
  LCDML.MENU_enRollover();
  LCDML.MENU_enScroll();
  device->setHandlePress(0, menuButton0Pressed);
  device->setHandleDoublePress(0, menuButton0DoublePressed);
  device->setHandlePress(1, menuButton1Pressed);
  device->setHandleDoublePress(1, menuButton1DoublePressed);
  device->setHandleLongPress(1, menuButton1LongPressed);
  device->setHandleEncoderChange(0, menuEncoder0Changed);
  device->setHandleEncoderChange(1, menuEncoder1Changed);
}
