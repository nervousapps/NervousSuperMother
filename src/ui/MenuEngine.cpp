// Menu engine implementation (pure — see MenuEngine.h). Compiled for both
// the firmware (Makefile) and the host tests (platformio build_src_filter).

#include "MenuEngine.h"
#include "OledCovenant.h" // kVisibleRows (the scroll-window row count)

namespace nsg {
namespace ui {

void MenuEngine::init(uint8_t bootScreen) {
  bootScreen_ = bootScreen;
  depth_ = 0;
  cursor_ = 0;
  prevEnc_[0] = prevEnc_[1] = 0;
  if (bootScreen != SCREEN_ROOT)
    stack_[depth_++] = SCREEN_ROOT;
  stack_[depth_++] = bootScreen;
  transition();
}

void MenuEngine::transition() {
  // Screen identity: the control map's page-slider override reads
  // ::ui().activePageId(); the menu is always open (there is no no-menu
  // screen — the T41 rule).
  ::ui().setInMenu(true);
  const MenuScreenDef *d = def();
  ::ui().setActivePage((d && d->kind == SCREEN_KIND_PARAM_PAGE) ? d->paramId
                                                              : 0);
  // The encoder trackers reset with the screen: the contract programming
  // re-pins the readers (nav to 0, pages to the current value), so the
  // first delta after a transition is computed against the pinned position.
  prevEnc_[0] = 0;
  prevEnc_[1] = 0;
  if (hooks_.contractChanged)
    hooks_.contractChanged(contract(), current());
}

void MenuEngine::notifyClosed(uint8_t screenId) {
  if (hooks_.screenClosed)
    hooks_.screenClosed(screenId);
}
void MenuEngine::notifyOpened(uint8_t screenId) {
  if (hooks_.screenOpened)
    hooks_.screenOpened(screenId);
}

void MenuEngine::open(uint8_t screenId, bool keepPlayerLock) {
  if (menuScreenDef(screenId) == nullptr)
    return;
  if (depth_ >= kMaxDepth) {
    // Deep nesting never happens in this tree; replace the top instead of
    // dropping the input.
    notifyClosed(current());
    depth_--;
  }
  notifyClosed(current());
  stack_[depth_++] = screenId;
  cursor_ = 0;
  // Every other menu entry starts unlocked: the player lock is a per-session
  // pin (the Samples load target, the player box), never carried across a
  // menu boundary — except the ENC1_SW long-press entry into Samples.
  if (!keepPlayerLock)
    ::ui().unlockPlayer();
  transition();
  notifyOpened(screenId);
}

void MenuEngine::back() {
  if (depth_ <= 1)
    return; // the root has no parent
  notifyClosed(current());
  depth_--;
  cursor_ = 0;
  transition();
  notifyOpened(current());
}

void MenuEngine::goHome() {
  depth_ = 0;
  cursor_ = 0;
  if (bootScreen_ != SCREEN_ROOT)
    stack_[depth_++] = SCREEN_ROOT;
  stack_[depth_++] = bootScreen_;
  ::ui().unlockPlayer();
  transition();
  notifyOpened(current());
}

void MenuEngine::setCursor(uint8_t c) {
  uint8_t n = rowCount();
  if (n == 0) {
    cursor_ = 0;
    return;
  }
  cursor_ = (uint8_t)clampInt((int)c, 0, (int)n - 1);
}

uint8_t MenuEngine::firstVisible() const {
  uint8_t n = rowCount();
  if (n <= (uint8_t)kVisibleRowsEnum())
    return 0;
  uint8_t first = (uint8_t)(((int)cursor_ / kVisibleRows) * kVisibleRows);
  // Clamp so the window always shows the last rows filled (improvement over
  // the T41 block scroll, which left short tails half-empty).
  uint8_t maxFirst = (uint8_t)(n - kVisibleRows);
  if (first > maxFirst)
    first = maxFirst;
  return first;
}

// kVisibleRows lives in the covenant; the engine only needs the number for
// the scroll window, so keep a local copy in sync (host-tested).
int MenuEngine::kVisibleRowsEnum() { return kVisibleRows; }

UiContract MenuEngine::contract() const {
  const MenuScreenDef *d = def();
  if (!d)
    return UiContract{ENC_ROLE_NONE, ENC_ROLE_NONE};

  if (d->kind == SCREEN_KIND_PARAM_PAGE) {
    // Player pages: ENC1 selects the player, ENC2 edits the value. Global
    // pages: ENC2 edits (the page programs its own domain), ENC1 idle.
    if (paramHasPlayerPage(d->paramId))
      return UiContract{ENC_ROLE_PLAYER, ENC_ROLE_PAGE_VALUE};
    return UiContract{ENC_ROLE_NONE, ENC_ROLE_PAGE_VALUE};
  }

  if (d->flags & SCREEN_FLAG_PLAYER_ROLE) {
    // Players list + Samples browser: ENC1 picks the player, ENC2 navigates
    // (the T41 special-cased these in onBaseEncoder; the contract now says
    // it once, so the encoder domain is programmed correctly there too).
    return UiContract{ENC_ROLE_PLAYER, ENC_ROLE_MENU_NAV};
  }

  if (d->kind == SCREEN_KIND_LIST)
    return UiContract{ENC_ROLE_NONE, ENC_ROLE_MENU_NAV};

  // Action screens: the encoders belong to the action (it programs whatever
  // domains it needs when it opens).
  return UiContract{ENC_ROLE_NONE, ENC_ROLE_NONE};
}

bool MenuEngine::onEncoderTurn(uint8_t encoderIndex, long rawValue) {
  if (encoderIndex > 1)
    return false;
  const MenuScreenDef *d = def();
  if (!d)
    return false;

  if (d->kind == SCREEN_KIND_LIST) {
    if (encoderIndex == 1) {
      // ENC2: cursor navigation, wrap-aware across the 0..kNavEncoderMax
      // reader domain (the T41 BT_down/BT_up behavior).
      long delta = wrapDiff(rawValue, prevEnc_[1], kNavEncoderMax);
      prevEnc_[1] = rawValue;
      uint8_t n = rowCount();
      if (delta != 0 && n > 0) {
        int c = (int)cursor_ + (int)delta;
        c = ((c % (int)n) + (int)n) % (int)n; // wrap at the ends
        cursor_ = (uint8_t)c;
      }
      return true;
    }
    if (encoderIndex == 0 && (d->flags & SCREEN_FLAG_PLAYER_ROLE)) {
      prevEnc_[0] = rawValue;
      if (!::ui().isPlayerLocked() && hooks_.playerSelected)
        hooks_.playerSelected(clampInt((int)rawValue, 0, 7));
      return true;
    }
    prevEnc_[encoderIndex] = rawValue;
    return false;
  }

  if (d->kind == SCREEN_KIND_PARAM_PAGE) {
    if (encoderIndex == 1) {
      // ENC2 edits the page value (absolute reader value in the page's
      // domain — the page programmed it on open).
      prevEnc_[1] = rawValue;
      if (hooks_.pageValueChanged)
        hooks_.pageValueChanged(current(), rawValue);
      return true;
    }
    if (encoderIndex == 0 && paramHasPlayerPage(d->paramId)) {
      prevEnc_[0] = rawValue;
      if (!::ui().isPlayerLocked() && hooks_.playerSelected)
        hooks_.playerSelected(clampInt((int)rawValue, 0, 7));
      return true;
    }
    prevEnc_[encoderIndex] = rawValue;
    return false;
  }

  // Action screens: delegate everything.
  MenuEvent ev;
  ev.type = MENU_EVT_ENCODER;
  ev.encoder = encoderIndex;
  ev.value = rawValue;
  return hooks_.actionEvent ? hooks_.actionEvent(current(), ev) : false;
}

bool MenuEngine::onPress(uint8_t encoderIndex) {
  const MenuScreenDef *d = def();
  if (!d)
    return false;

  if (d->kind == SCREEN_KIND_LIST) {
    if (encoderIndex == 1) {
      // Enter: the target may veto (blocked "x" rows), else open the row.
      uint8_t row = cursor_;
      if (hooks_.listEnterVeto && hooks_.listEnterVeto(current(), row))
        return true;
      uint8_t child = menuListChild(current(), row);
      if (child != 0)
        open(child);
      return true;
    }
    if (encoderIndex == 0 && (d->flags & SCREEN_FLAG_PLAYER_ROLE)) {
      ::ui().togglePlayerLock();
      return true;
    }
    // Not consumed: the control-map dispatcher may fire a mapped target.
    return false;
  }

  if (d->kind == SCREEN_KIND_PARAM_PAGE) {
    if (encoderIndex == 1) {
      // Enter = confirm + back (the page persists on close).
      back();
      return true;
    }
    if (encoderIndex == 0 && paramHasPlayerPage(d->paramId)) {
      ::ui().togglePlayerLock();
      return true;
    }
    return false;
  }

  // Action screens: delegate; unconsumed means the engine ignores it (the
  // control-map dispatcher may fire a mapped encoder-switch target).
  MenuEvent ev;
  ev.type = MENU_EVT_PRESS;
  ev.encoder = encoderIndex;
  ev.value = 0;
  return hooks_.actionEvent ? hooks_.actionEvent(current(), ev) : false;
}

bool MenuEngine::onLongPress(uint8_t encoderIndex) {
  if (encoderIndex == 0) {
    // ENC1_SW long press: jump straight to the Samples menu from anywhere,
    // preserving the player lock so a pinned player loads on the first
    // Enter (the T41 menuButton0LongPressed). No-op when already there.
    if (current() != SCREEN_SAMPLES)
      open(SCREEN_SAMPLES, /*keepPlayerLock=*/true);
    return true;
  }
  if (encoderIndex == 1) {
    // ENC2_SW long press: home (the boot screen), from anywhere.
    goHome();
    return true;
  }
  return false;
}

bool MenuEngine::onDoublePress(uint8_t encoderIndex) {
  if (encoderIndex == 1) {
    // Actions may consume it as an internal step back (the Samples browser
    // samples->folders, the control-map editor player->parameter list).
    if (isAction()) {
      MenuEvent ev;
      ev.type = MENU_EVT_DOUBLE_PRESS;
      ev.encoder = 1;
      ev.value = 0;
      if (hooks_.actionEvent && hooks_.actionEvent(current(), ev))
        return true;
    }
    back();
    return true;
  }
  // ENC1_SW double press: reserved (the T41 cleared the pending press).
  return false;
}

} // namespace ui
} // namespace nsg