#ifndef UI_CONTEXT_H
#define UI_CONTEXT_H

// ============================================================
// UI CONTEXT — the Screen the device is currently showing, and the control
// contract that goes with it.
//
// A Screen is the base screen (list, or the bank/sample navigation) or a menu
// page. Each screen has ONE control contract: what each encoder does, and
// which slider map applies. The context owns the screen identity and derives
// the contract; transitions apply it exactly once (applyEncoderContract).
//
// This header is PURE (identity + contract derivation): no Arduino/LCDML/SD
// includes. The wiring (LCDML callbacks, encoder programming, nav machine)
// lives in UiContext.cpp.
// ============================================================

#include <stdint.h>

#include "Parameters.h"

/** Idle screen navigation state machine (3 states). */
enum IdleNavState : uint8_t { NAV_PLAYER_SELECT = 0, NAV_BANK_SELECT = 1, NAV_SAMPLE_SELECT = 2 };

// Base-screen list (idle, no menu open): ENC1 navigates, ENC1_SW enters.
#define BASE_LIST_COUNT 9
#define BASE_LIST_MAX (BASE_LIST_COUNT - 1)
static const char *const BASE_LIST_ITEMS[BASE_LIST_COUNT] = {
  "Players", "Samples", "I2S in", "USB in", "Reverb", "Control Map", "Patch", "MIDI ch", "Save"};

// What one encoder does on the current screen.
enum EncoderRole : uint8_t {
  ENC_ROLE_NONE = 0,   // not programmed by the context
  ENC_ROLE_BASE_LIST,  // navigates the base-screen list
  ENC_ROLE_PLAYER,     // selects the player (0-7)
  ENC_ROLE_MENU_NAV,   // navigates inside the LCDML menu
  ENC_ROLE_BANK,       // selects a bank
  ENC_ROLE_SAMPLE,     // selects a sample inside a bank
  ENC_ROLE_PAGE_VALUE, // edits the open page's value (the page programs it)
};

struct UiContract {
  EncoderRole enc0; // ENC1 (reader index 0)
  EncoderRole enc1; // ENC2 (reader index 1)
};

// The ONE derivation of "what do the encoders do on this screen" — previously
// written out across clip_spinner.h and MenuInit.cpp.
// `functionId` is the LCDML function id of the open menu element (0 when none
// is active, e.g. the root menu page).
inline UiContract deriveUiContract(bool inMenu, uint8_t activePageId, bool pageHasPlayer,
                                   IdleNavState navState, uint8_t functionId = 0) {
  if (inMenu) {
    if (functionId >= 3 && functionId <= 13) {
      // Players menu (ids 3-13): ENC1 selects/locks the player number (0-7).
      if (pageHasPlayer)
        // Player parameter pages: ENC2 edits the open parameter value.
        return {ENC_ROLE_PLAYER, ENC_ROLE_PAGE_VALUE};
      // Players base page: ENC2 has no dedicated role here.
      return {ENC_ROLE_PLAYER, ENC_ROLE_NONE};
    }
    if (activePageId == 0)
      return {ENC_ROLE_NONE, ENC_ROLE_MENU_NAV};
    if (pageHasPlayer)
      return {ENC_ROLE_PLAYER, ENC_ROLE_PAGE_VALUE};
    return {ENC_ROLE_NONE, ENC_ROLE_PAGE_VALUE};
  }
  switch (navState) {
  case NAV_BANK_SELECT:
    // ENC1 selects the player number, ENC2 selects the bank (folder)
    return {ENC_ROLE_PLAYER, ENC_ROLE_BANK};
  case NAV_SAMPLE_SELECT:
    // ENC1 selects the player number, ENC2 selects the sample
    return {ENC_ROLE_PLAYER, ENC_ROLE_SAMPLE};
  case NAV_PLAYER_SELECT:
  default:
    // ENC1 navigates the base list; ENC2 is unused here (player selection
    // happens in the bank/sample states via ENC1)
    return {ENC_ROLE_BASE_LIST, ENC_ROLE_NONE};
  }
}

// Forward declared here so the inline UiContext::contract() can call it;
// defined below the class (polls LCDML).
uint8_t uiFunctionId();

class UiContext {
public:
  // ---- screen identity (owned here, not in appState) ----
  bool inMenu() const {
    return inMenu_;
  }
  uint8_t activePageId() const {
    return activePageId_;
  }
  IdleNavState navState() const {
    return navState_;
  }
  uint8_t baseListIndex() const {
    return baseListIndex_;
  }

  void setInMenu(bool active) {
    inMenu_ = active;
  }
  void setActivePage(uint8_t pageId) {
    activePageId_ = pageId;
  }
  void setNavState(IdleNavState state) {
    navState_ = state;
  }
  void setBaseListIndex(uint8_t index) {
    baseListIndex_ = index;
  }

  // ---- derived contract ----
  bool activePageHasPlayer() const {
    return paramHasPlayerPage(activePageId_);
  }
  bool isPlayerLocked() const {
    return playerLocked_;
  }
  void lockPlayer() {
    playerLocked_ = true;
  }
  void unlockPlayer() {
    playerLocked_ = false;
  }
  void togglePlayerLock() {
    playerLocked_ = !playerLocked_;
  }
  UiContract contract() const {
    return deriveUiContract(inMenu_, activePageId_, activePageHasPlayer(), navState_,
                            uiFunctionId());
  }

  // ---- wiring (UiContext.cpp) ----
  void applyEncoderContract(); // program both encoders from the contract, once
  void openMenu(uint8_t id);   // enter the menu at a submenu or function id
  void exitToBase();           // leave the menu, back to the base screen
  void onBaseActivate();       // ENC1_SW on the base screen
  void onBaseEncoder(long value);
  void onMenuEncoder(long value);
  void onNavShortPress();
  void onNavDoublePress();
  void onNavLongPress();

private:
  bool inMenu_ = false;
  uint8_t activePageId_ = 0; // 0 = no parameter page open (base / submenu)
  IdleNavState navState_ = NAV_PLAYER_SELECT;
  uint8_t baseListIndex_ = 0;
  bool playerLocked_ = false; // player locked in the Players menu
};

// Forward declared so UiContext::contract() can call it; defined below the class.
uint8_t uiFunctionId();

inline UiContext &ui() {
  static UiContext instance;
  return instance;
}

#endif // UI_CONTEXT_H
