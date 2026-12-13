#include "MenuInit.h"
#include "ControlMap.h"
#include "UiContext.h"
#include "clip_spinner.h"
#include "display_utils.h"
#include "menu/MenuCallbacks.h"
#include <NervousSuperMother.h>
#include <hardware/HardwareControls.h>

LCDMenuLib2_menu LCDML_0(255, 0, 0, NULL, NULL);

#include "MenuDefinition.h"

LCDMenuLib2 LCDML(LCDML_0, _LCDML_DISP_rows, _LCDML_DISP_cols, lcdml_menu_display, lcdml_menu_clear,
                  lcdml_menu_control);

void lcdml_menu_display(void) {
  if (!ui().inMenu())
    return;

  bool menuUpdate = LCDML.DISP_checkMenuUpdate();
  bool cursorUpdate = LCDML.DISP_checkMenuCursorUpdate();
  if (!menuUpdate && !cursorUpdate)
    return;

  if (menuUpdate)
    LCDML.DISP_clear();

  // The Players parameter list reserves col 17 row 1 for the selected player
  // number (drawn after the rows, like the Samples menu) and marks with "x"
  // the rows whose parameter the selected player lacks, so its row text stops
  // at col 16.
  const bool playersList = UI_playersListDisplayed();

  // `selectedRow` is also what the scrollbar brackets: the row whose line is
  // actually selected (see drawLeftScrollbar).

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
          content_text[playersList ? _LCDML_DISP_cols - 4 : _LCDML_DISP_cols - 3] = '\0';
          uint8_t textCol = 1;
          if (playersList && UI_playerLacksParam(tmp->getID())) {
            // "xVolume": the selected player has no clip for this parameter.
            lcd.setCursor(1, n);
            lcd.print(n == selectedRow ? 'X' : 'x');
            textCol = 2;
          }
          if (n == selectedRow) {
            for (char *p = content_text; *p; p++)
              *p = (char)toupper((unsigned char)*p);
          }
          lcd.setCursor(textCol, n);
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

  // The scrollbar brackets `selectedRow` so the selected line is readable at a
  // glance; the thumb keeps marking the proportional position.
  drawLeftScrollbar(LCDML.MENU_getCursorPosAbs(), LCDML.MENU_getChilds(), selectedRow);

  if (playersList)
    UI_playersListDrawNumber();
}

void lcdml_menu_clear(void) {
  lcd.clear();
}

void initLCDMenu(void) {
  LCDML_setup(_LCDML_DISP_cnt);
  LCDML.MENU_enRollover();
  LCDML.MENU_enScroll();
  NervousSuperMother *dev = NervousSuperMother::getInstance();
  dev->setHandlePress(0, uiButton0Pressed);
  dev->setHandleDoublePress(0, uiButton0DoublePressed);
  dev->setHandleLongPress(0, uiButton0LongPressed);
  dev->setHandlePress(1, uiButton1Pressed);
  dev->setHandleDoublePress(1, uiButton1DoublePressed);
  dev->setHandleLongPress(1, uiButton1LongPressed);
  // Encoder events go straight to the UI context (see UiContext.cpp)
  dev->setHandleEncoderChange(0, [](byte inputIndex, long value) { ui().onBaseEncoder(value); });
  dev->setHandleEncoderChange(1, [](byte inputIndex, long value) { ui().onMenuEncoder(value); });

  // Program the menu contract at boot. This must not rely on
  // OTHER_jumpToFunc(UI_func_main_screen): that function is not a registered
  // menu element, so the jump is a no-op and ENC1 kept its default range of 0
  // (dead until the first menu round-trip).
  ui().applyEncoderContract();
  setPreviousMenuEncoder0(0);
}
