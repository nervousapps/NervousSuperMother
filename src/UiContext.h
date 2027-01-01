#ifndef UI_CONTEXT_H
#define UI_CONTEXT_H

// ============================================================
// UI CONTEXT — the Screen the device is currently showing, and the
// control contract that goes with it.
//
// A Screen is a menu page (submenu, list or open parameter page); the menu
// tree itself is the UI and carries the home screen (there is no separate
// no-menu screen). Each screen has ONE control contract: what each encoder
// does, and which slider map applies. The context owns the screen identity
// and derives the contract.
//
// This header is PURE (identity + contract derivation): no hardware, menu or
// SD includes. In the Daisy firmware the menu engine (src/ui/MenuEngine +
// MenuScreens) owns screen identity and the encoder presses; this module
// provides the frozen contract derivation used by the hardware dispatchers
// and the host tests.
// ============================================================

#include <stdint.h>

#include "Parameters.h"

// What one encoder does on the current screen.
enum EncoderRole : uint8_t {
  ENC_ROLE_NONE = 0,   // not programmed by the context
  ENC_ROLE_PLAYER,     // selects the player (0-7)
  ENC_ROLE_MENU_NAV,   // navigates inside the menu
  ENC_ROLE_PAGE_VALUE, // edits the open page's value (the page programs it)
};

struct UiContract {
  EncoderRole enc0; // ENC1 (reader index 0)
  EncoderRole enc1; // ENC2 (reader index 1)
};

// The ONE derivation of "what do the encoders do on this screen".
// `activePageId` is the id of the open parameter page (0 on a list, no page
// open); `pageHasPlayer` says it is a player parameter page, on which ENC1
// selects the player exactly like the Samples menu. The home screen (menu
// list with no page open) navigates nothing.
inline UiContract deriveUiContract(bool inMenu, uint8_t activePageId, bool pageHasPlayer) {
  if (inMenu) {
    if (activePageId == 0)
      return {ENC_ROLE_NONE, ENC_ROLE_MENU_NAV};
    if (pageHasPlayer)
      // Player parameter pages: ENC1 selects the player, ENC2 edits the value.
      return {ENC_ROLE_PLAYER, ENC_ROLE_PAGE_VALUE};
    // Global parameter pages: ENC2 edits the value (the page programs the
    // encoder domain itself, ENC1 has no role).
    return {ENC_ROLE_NONE, ENC_ROLE_PAGE_VALUE};
  }
  return {ENC_ROLE_NONE, ENC_ROLE_NONE};
}

class UiContext {
public:
  // ---- screen identity (owned here, not in appState) ----
  bool inMenu() const {
    return inMenu_;
  }
  uint8_t activePageId() const {
    return activePageId_;
  }

  void setInMenu(bool active) {
    inMenu_ = active;
  }
  void setActivePage(uint8_t pageId) {
    activePageId_ = pageId;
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
    return deriveUiContract(inMenu_, activePageId_, activePageHasPlayer());
  }

private:
  bool inMenu_ = false;
  uint8_t activePageId_ = 0;  // 0 = no parameter page open (home / submenu)
  bool playerLocked_ = false; // player locked (ENC1 press) in the Players/Samples menus
};

inline UiContext &ui() {
  static UiContext instance;
  return instance;
}

#endif // UI_CONTEXT_H
