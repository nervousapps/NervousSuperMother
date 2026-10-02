#include "Arduino.h"
#include <LiquidCrystal.h>
#include "hardware/pins.h"
#include "display/Display.h"

LiquidCrystal lcd(DISPLAY_RS, DISPLAY_E, DISPLAY_DB4, DISPLAY_DB5, DISPLAY_DB6, DISPLAY_DB7);
