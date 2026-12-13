// ============================================================
// UI CONTEXT — wiring: LCDML callbacks, encoder programming, nav machine.
// Screen identity and the pure contract derivation live in UiContext.h.
//
// The active page id is stored here at menu transitions (lcdml_menu_control
// is the ONLY place that polls LCDML.FUNC_getID()); the parameter model and
// the control map read it from the context instead of the menu framework.
// ============================================================

#include <Arduino.h>
#include <NervousSuperMother.h>

#include "AppState.h"
#include "BankManager.h"
#include "Settings.h"
#include "UiContext.h"
#include "clip_spinner.h"
#include "menu/MenuCallbacks.h"
#include "menu/MenuInit.h"

void load_sd_sample(long clipIndex);

static const long MENU_ENCODER_MAX = 127;
static const unsigned long IDLE_BTN_DOUBLE_MAX = 300;

static long previousMenuEncoder0 = 0;
static bool menuEncoder0Editing = false;
static uint8_t menuEditorFunction = _LCDML_NO_FUNC;
static bool pendingButtonPress[2] = {false, false};
static unsigned long pendingButtonPressAt[2] = {0, 0};

static void prepareMenuEditor(uint8_t functionId);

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

// Program both encoders from the screen's contract. Called once per
// transition instead of scattering updateEncodeurs* writes across the UI.
void UiContext::applyEncoderContract() {
  UiContract c = contract();
  NervousSuperMother *dev = NervousSuperMother::getInstance();

  if (c.enc0 == ENC_ROLE_BASE_LIST) {
    dev->updateEncodeursMaxValue(0, BASE_LIST_MAX);
    dev->updateEncodeursValue(0, baseListIndex_);
  } else if (c.enc0 == ENC_ROLE_PLAYER) {
    dev->updateEncodeursMaxValue(0, 7);
    dev->updateEncodeursValue(0, appState().playerIndex);
  }

  switch (c.enc1) {
  case ENC_ROLE_PLAYER:
    dev->updateEncodeursMaxValue(1, 7);
    dev->updateEncodeursValue(1, appState().playerIndex);
    break;
  case ENC_ROLE_MENU_NAV:
    dev->updateEncodeursMaxValue(1, MENU_ENCODER_MAX);
    dev->updateEncodeursValue(1, 0);
    break;
  case ENC_ROLE_BANK:
    if (banks().totalDirectories > 0) {
      dev->updateEncodeursMaxValue(1, banks().totalDirectories - 1);
      dev->updateEncodeursValue(1, appState().numDirectory);
    }
    break;
  case ENC_ROLE_SAMPLE:
    if (banks().directoriesList[appState().numDirectory].numberFile > 0) {
      dev->updateEncodeursMaxValue(1,
                                   banks().directoriesList[appState().numDirectory].numberFile - 1);
      dev->updateEncodeursValue(1, appState().numFile);
    }
    break;
  case ENC_ROLE_PAGE_VALUE:
  case ENC_ROLE_NONE:
  default:
    // The open page programs its own value domain (see the parameter table).
    break;
  }
}

// Enter the menu at a specific element (submenu or FUNC) from the base list.
// `keepPlayerLock` carries a locked player across the boundary — only the
// ENC1_SW long-press entry into Samples asks for it, so a pinned player loads
// immediately there.
void UiContext::openMenu(uint8_t id, bool keepPlayerLock) {
  setInMenu(true);
  setActivePage(0);
  menuEncoder0Editing = false;
  menuEditorFunction = _LCDML_NO_FUNC;
  previousMenuEncoder0 = 0;
  // Every other menu entry starts unlocked: the player lock is a per-session
  // pin (the Samples load target, the idle player number), never carried
  // across a menu boundary.
  if (!keepPlayerLock)
    unlockPlayer();
  applyEncoderContract();
  LCDML.OTHER_jumpToID(id);
}

// Exit the menu entirely: back to the base list (idle screen)
void UiContext::exitToBase() {
  setInMenu(false);
  setActivePage(0);
  menuEncoder0Editing = false;
  menuEditorFunction = _LCDML_NO_FUNC;
  applyEncoderContract();
  previousMenuEncoder0 = baseListIndex_;
  unlockPlayer(); // leaving any menu unlocks the player
}

// Base list item activation (ENC1_SW on the idle screen)
void UiContext::onBaseActivate() {
  switch (baseListIndex_) {
  case 0:
    openMenu(3); // Players
    break;
  case 1: // Samples -> open the LCDML Samples menu (id 145), like all other menu entries
    openMenu(SAMPLE_MENU_ID);
    break;
  case 2:
    openMenu(21); // I2S input -> I2S2 volume page
    break;
  case 3:
    openMenu(23); // USB input -> USB volume page
    break;
  case 4:
    openMenu(15); // Reverb submenu
    break;
  case 5:
    openMenu(28); // Slides -> control map customization
    break;
  case 6:
    openMenu(0); // Patch
    break;
  case 7:
    openMenu(26); // MIDI channel
    break;
  case 8:
    openMenu(27); // Save settings
    break;
  default:
    break;
  }
}

// ENC1 (encoder 0): base-screen list navigation when in PLAYER_SELECT, or
// player number selection during bank/sample navigation (BANK_SELECT /
// SAMPLE_SELECT). In the Players menu, Enc1 selects the player number (turn)
// and locks/unlocks it (press, handled in lcdml_menu_control).
void UiContext::onBaseEncoder(long value) {
  if (inMenu_) {
    // In the Players menu and the Samples menu, Enc1 selects the player
    // number: turn = pick 0-7 (blocked while locked), press = lock/unlock
    // (handled in lcdml_menu_control). On an open parameter page the player
    // also drives the page; on the Players list it drives the "x" marks and
    // the player number.
    uint8_t funcId = LCDML.FUNC_getID();
    if (funcId != _LCDML_NO_FUNC && isPlayerParamPage(funcId) && ui().activePageId() == funcId) {
      // Open parameter page: refresh the page for the new player (the page id
      // is also returned while a page is merely highlighted on a list, hence
      // the activePageId check).
      if (!ui().isPlayerLocked() && appState().playerIndex != value) {
        appState().playerIndex = constrain(value, 0, 7);
        NervousSuperMother::getInstance()->updateEncodeursValue(0, appState().playerIndex);
        UI_menuRefreshHardwareParameter(funcId);
        // Re-pin ENC2 (the value editor) to the new player's value, like
        // notifyHardwareParameter does for hardware-driven changes, so the
        // next turn does not jump from the old player's position.
        const ParamId paramId = paramIdForPage(funcId);
        NervousSuperMother::getInstance()->updateEncodeursValue(
          1,
          paramEncoderFromNormalized(paramId, paramRead(paramId, (uint8_t)appState().playerIndex)));
      }
    } else if (UI_playersListDisplayed()) {
      // Players list: the "x" marks and the player number follow the player.
      if (!ui().isPlayerLocked() && appState().playerIndex != value) {
        appState().playerIndex = constrain(value, 0, 7);
        NervousSuperMother::getInstance()->updateEncodeursValue(0, appState().playerIndex);
        LCDML.DISP_menuUpdate();
      }
    } else if (ui().activePageId() == SAMPLE_MENU_ID) {
      // Samples menu: turn to pick the player number that receives the sample
      // (press ENC1 to select/invert it). When locked, the player is fixed.
      if (!ui().isPlayerLocked() && appState().playerIndex != value) {
        appState().playerIndex = constrain(value, 0, 7);
        NervousSuperMother::getInstance()->updateEncodeursValue(0, appState().playerIndex);
      }
    }
    return;
  }

  if (navState_ == NAV_PLAYER_SELECT) {
    long diff = wrapDiff(value, previousMenuEncoder0, BASE_LIST_MAX);
    if (diff != 0) {
      setBaseListIndex(constrain(baseListIndex_ + (diff > 0 ? 1 : -1), 0, BASE_LIST_MAX));
      previousMenuEncoder0 = value;
    }
  } else if (navState_ == NAV_BANK_SELECT || navState_ == NAV_SAMPLE_SELECT) {
    // Select the player number that will receive the loaded sample.
    if (appState().playerIndex != value) {
      appState().playerIndex = constrain(value, 0, 7);
    }
  }
}

// ENC2 (encoder 1): navigation/editing inside menus; idle nav state machine
// (player select / bank select / sample select) on the base screen
void UiContext::onMenuEncoder(long value) {
  if (inMenu_) {
    uint8_t functionId = LCDML.FUNC_getID();
    if (functionId == SAMPLE_MENU_ID) {
      // Encoder 2 scrolls the folder / sample list cursor in the Samples menu.
      int count = 0;
      if (appState().sampleMenuLevel == 0) {
        count = banks().totalDirectories;
      } else if (appState().numDirectory >= 0 &&
                 appState().numDirectory < banks().totalDirectories) {
        count = banks().directoriesList[appState().numDirectory].numberFile;
      }
      if (count > 0 && appState().sampleMenuCursor != value) {
        appState().sampleMenuCursor = constrain(value, 0, count - 1);
        NervousSuperMother::getInstance()->updateEncodeursValue(1, appState().sampleMenuCursor);
      }
      return;
    }
    if (functionId != _LCDML_NO_FUNC) {
      const ParamId paramId = paramIdForPage(functionId);
      const ParamDef *def = paramDef(paramId);
      appState().enc0Val = value;
      if (def && def->write) {
        // Value edit: apply once, right here (event-driven). The shared page
        // no longer polls the encoder value and re-applies it. Per-player
        // pages edit their own player, global pages the selected one.
        int pp = playerForPage(functionId);
        uint8_t player = pp >= 0 ? (uint8_t)pp : (uint8_t)appState().playerIndex;
        paramApply(paramId, player, paramNormalizedFromEncoder(paramId, value));
      }
      prepareMenuEditor(functionId);
      return;
    }

    if (menuEncoder0Editing) {
      menuEncoder0Editing = false;
      menuEditorFunction = _LCDML_NO_FUNC;
      setActivePage(0);
      previousMenuEncoder0 = 0;
      applyEncoderContract();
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

  switch (navState_) {
  case NAV_PLAYER_SELECT:
    // ENC2 no longer selects the player here — ENC1 handles player selection
    // in onBaseEncoder() during bank/sample navigation.
    break;
  case NAV_BANK_SELECT:
    if (banks().totalDirectories > 0 && appState().numDirectory != value) {
      appState().numDirectory = constrain(value, 0, banks().totalDirectories - 1);
      appState().numFile = 0;
    }
    break;
  case NAV_SAMPLE_SELECT:
    if (banks().directoriesList[appState().numDirectory].numberFile > 0 &&
        appState().numFile != value) {
      appState().numFile =
        constrain(value, 0, banks().directoriesList[appState().numDirectory].numberFile - 1);
    }
    break;
  }
}

// Short press (click) on ENC2_SW on the base screen:
// PLAYER_SELECT: lock player -> BANK_SELECT; BANK_SELECT: (dead end, samples
// are now opened via the LCDML Samples menu).
void UiContext::onNavShortPress() {
  switch (navState_) {
  case NAV_PLAYER_SELECT:
    setNavState(NAV_BANK_SELECT);
    applyEncoderContract();
    break;
  case NAV_BANK_SELECT:
    // Dead end: samples are now opened via the LCDML Samples menu.
    break;
  case NAV_SAMPLE_SELECT:
    // Dead end: samples are opened via the LCDML Samples menu.
    break;
  }
}

// Double press: back one nav level (SAMPLE -> BANK -> PLAYER)
void UiContext::onNavDoublePress() {
  clipLoadSpinnerStop();
  switch (navState_) {
  case NAV_SAMPLE_SELECT:
    // Double press in the sample list: back up to the bank/folder list.
    setNavState(NAV_BANK_SELECT);
    applyEncoderContract();
    break;
  case NAV_BANK_SELECT:
    setNavState(NAV_PLAYER_SELECT);
    applyEncoderContract();
    previousMenuEncoder0 = baseListIndex_;
    break;
  case NAV_PLAYER_SELECT:
  default:
    break;
  }
}

// Long press: unlock the player and return to PLAYER_SELECT from any state
void UiContext::onNavLongPress() {
  if (navState_ == NAV_BANK_SELECT) {
    clipLoadSpinnerStop();
    setNavState(NAV_PLAYER_SELECT);
    applyEncoderContract();
    previousMenuEncoder0 = baseListIndex_;
  }
}

uint8_t uiFunctionId() {
  return LCDML.FUNC_getID();
}

// Track the open parameter page. lcdml_menu_control is the ONLY place that
// polls LCDML.FUNC_getID(); everyone else reads ui().activePageId().
static void prepareMenuEditor(uint8_t functionId) {
  if (menuEncoder0Editing && menuEditorFunction == functionId)
    return;

  menuEncoder0Editing = true;
  menuEditorFunction = functionId;
  LCDML.FUNC_setLoopInterval(20);
  ui().setActivePage(functionId);
  ui().applyEncoderContract();
  if (paramHasPlayerPage(functionId)) {
    UI_menuRefreshHardwareParameter(functionId);
  }
}

static void menuButton0Pressed(byte inputIndex) {
  pendingButtonPress[0] = true;
  pendingButtonPressAt[0] = millis();
}

// ENC1_SW double press: reserved — player lock/unlock is a single press and a
// long press (Samples shortcut) never double-fires.
static void menuButton0DoublePressed(byte inputIndex) {
  pendingButtonPress[0] = false;
}

// ENC1_SW long press: jump straight to the Samples menu from anywhere (idle
// base screen, the Players list, open parameter pages). The player lock is
// preserved so a pinned player loads on the first Enter; long-pressing while
// Samples is already open is a no-op.
static void menuButton0LongPressed(byte inputIndex) {
  pendingButtonPress[0] = false; // a long hold is never a short press
  if (!ui().inMenu() || ui().activePageId() != SAMPLE_MENU_ID)
    ui().openMenu(SAMPLE_MENU_ID, /*keepPlayerLock=*/true);
}

static void menuButton1Pressed(byte inputIndex) {
  pendingButtonPress[1] = true;
  pendingButtonPressAt[1] = millis();
}

// ENC2_SW double press: up one menu level (in menu) / back one nav level (idle)
static void menuButton1DoublePressed(byte inputIndex) {
  pendingButtonPress[1] = false;
  if (ui().inMenu()) {
    LCDML.BT_quit();
    menuEncoder0Editing = false;
    menuEditorFunction = _LCDML_NO_FUNC;
    ui().setActivePage(0);
    previousMenuEncoder0 = 0;
    ui().applyEncoderContract();
  } else {
    ui().onNavDoublePress();
  }
}

// ENC2_SW long press: exit to the base screen
static void menuButton1LongPressed(byte inputIndex) {
  pendingButtonPress[1] = false;
  pendingButtonPress[0] = false;
  if (!ui().inMenu()) {
    ui().onNavLongPress();
  }
  ui().exitToBase();
}

void lcdml_menu_control(void) {
  LCDML.BT_setup();
  if (ui().inMenu() && LCDML.FUNC_loop()) {
    prepareMenuEditor(LCDML.FUNC_getID());
  }
  if (ui().inMenu() && !LCDML.FUNC_loop() && menuEncoder0Editing) {
    menuEncoder0Editing = false;
    menuEditorFunction = _LCDML_NO_FUNC;
    ui().setActivePage(0);
    previousMenuEncoder0 = 0;
    ui().applyEncoderContract();
  }

  // Players list: the player number / "X" flash owns col 17 row 1 (the rows
  // themselves are rendered by lcdml_menu_display).
  UI_playersListTick();

  for (byte button = 0; button < 2; button++) {
    if (!pendingButtonPress[button] ||
        millis() - pendingButtonPressAt[button] <= IDLE_BTN_DOUBLE_MAX) {
      continue;
    }

    pendingButtonPress[button] = false;
    if (button == 0) {
      // ENC1_SW short press: player number lock/unlock. Turning ENC1 selects
      // the player; this press toggles the lock on that player. (A long press
      // opens the Samples menu instead — see menuButton0LongPressed.)
      ui().togglePlayerLock();
      if (UI_playersListDisplayed())
        LCDML.DISP_menuUpdate(); // the list's player number inverts
    } else if (ui().inMenu()) {
      // ENC2_SW: enter item / confirm inside menus
      if (UI_playersListRowBlocked()) {
        // The selected player has no clip for this parameter: refuse with the
        // 3x "X" flash at the player-number spot instead of opening the page.
        UI_playersListFlashStart();
      } else {
        LCDML.BT_enter();
      }
    } else {
      ui().onNavShortPress();
    }
  }
}

// Registered by initLCDMenu (MenuInit.cpp) as thin forwards to the context.
void uiButton0Pressed(byte inputIndex) {
  menuButton0Pressed(inputIndex);
}
void uiButton0DoublePressed(byte inputIndex) {
  menuButton0DoublePressed(inputIndex);
}
void uiButton0LongPressed(byte inputIndex) {
  menuButton0LongPressed(inputIndex);
}
void uiButton1Pressed(byte inputIndex) {
  menuButton1Pressed(inputIndex);
}
void uiButton1DoublePressed(byte inputIndex) {
  menuButton1DoublePressed(inputIndex);
}
void uiButton1LongPressed(byte inputIndex) {
  menuButton1LongPressed(inputIndex);
}
