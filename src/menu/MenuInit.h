#ifndef MENU_INIT_H
#define MENU_INIT_H

#include "MenuCallbacks.h"
#include <LCDMenuLib2.h>
#include <LiquidCrystal.h>

#define _LCDML_DISP_rows 2
#define _LCDML_DISP_cols 20
#define _LCDML_DISP_cfg_cursor 0x7E
// No LCDML scrollbar: columns 18-19 always show the peak meter
#define _LCDML_DISP_cfg_scrollbar 0

extern LiquidCrystal lcd;
extern LCDMenuLib2 LCDML;
// extern NervousSuperMother *device; - replaced with NervousSuperMother::getInstance()

void lcdml_menu_display(void);
void lcdml_menu_clear(void);
void lcdml_menu_control(void);
void initLCDMenu(void);

void setPreviousMenuEncoder0(long value);

// Button callbacks (defined in UiContext.cpp, forwarded to the UI context)
void uiButton0Pressed(byte inputIndex);
void uiButton0DoublePressed(byte inputIndex);
void uiButton0LongPressed(byte inputIndex);
void uiButton1Pressed(byte inputIndex);
void uiButton1DoublePressed(byte inputIndex);
void uiButton1LongPressed(byte inputIndex);

#endif
