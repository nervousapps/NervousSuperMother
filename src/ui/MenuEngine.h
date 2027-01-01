#ifndef NSG_UI_MENU_ENGINE_H
#define NSG_UI_MENU_ENGINE_H

// ============================================================
// MENU ENGINE — the pure navigation state machine (Phase 4).
//
// Replaces LCDMenuLib2's navigation + the T41 UiContext wiring. The engine
// owns:
//   - the screen stack (push/pop/home) and the list cursor + scroll window
//   - the encoder contract derivation (the ONE rule, ported from
//     deriveUiContract: lists navigate with ENC2, player pages edit with
//     ENC2 and pick the player with ENC1, global pages edit with ENC2)
//   - the player lock (delegated to ui(), the single owner) and the active
//     page id (ui().setActivePage — the control map's page-slider override
//     reads it)
//   - event routing: lists/pages navigate natively; ACTION screens delegate
//     every event to the target-registered hook (which may consume it —
//     e.g. the Samples browser turning a double-press into a level-up)
//
// What the engine does NOT own: rendering, labels, audio/settings effects.
// Those live behind the hooks (target side, src/ui/MenuScreens): the target
// programs the encoder domains from contractChanged(), applies parameter
// edits from pageValueChanged(), routes player picks from playerSelected(),
// and implements action-screen behavior in actionEvent().
//
// PURE: no libDaisy, no hardware — host-tested (test/test_menu_engine).
// ============================================================

#include "MenuTree.h"
#include "Parameters.h"
#include "UiContext.h"

#include <stdint.h>

namespace nsg {
namespace ui {

enum MenuEventType : uint8_t {
  MENU_EVT_ENCODER = 0, // value = raw reader value; encoder = 0/1
  MENU_EVT_PRESS = 1,
  MENU_EVT_LONG_PRESS = 2,
  MENU_EVT_DOUBLE_PRESS = 3,
};

struct MenuEvent {
  uint8_t type;
  uint8_t encoder; // 0 = ENC1, 1 = ENC2
  long value;
};

// Target-side seams (plain function pointers; null = unimplemented).
struct MenuEngineHooks {
  // Screen transition: program both encoder domains from the contract
  // (NervousSuperGirl::updateEncodeursMaxValue/Value).
  void (*contractChanged)(const UiContract &contract, uint8_t screenId);
  // ENC1 turn on a player-role screen: absolute player 0..7 (the target
  // applies it to appState and re-pins the page's value encoder).
  void (*playerSelected)(int player);
  // ENC2 turn on a parameter page: raw reader value in the page's domain
  // (the target converts + applies via the parameter table).
  void (*pageValueChanged)(uint8_t screenId, long encoderValue);
  // List Enter veto (the Players list refuses rows the selected player
  // lacks — the "x" flash). True = consumed, the row does not open.
  bool (*listEnterVeto)(uint8_t screenId, uint8_t row);
  // Action screen event. True = consumed by the action.
  bool (*actionEvent)(uint8_t screenId, const MenuEvent &event);
  // Screen opened / closed (side effects: page save on close, screen
  // reset on open).
  void (*screenOpened)(uint8_t screenId);
  void (*screenClosed)(uint8_t screenId);
};

class MenuEngine {
public:
  enum : uint8_t { kMaxDepth = 4 };
  // The wrap-around navigation domain (the T41 MENU_ENCODER_MAX): ENC2 on
  // lists is programmed to this and deltas are computed wrap-aware.
  enum : int16_t { kNavEncoderMax = 127 };

  // Boot: the stack becomes [ROOT, bootScreen] (the T41 booted into the
  // Players list with the root above it; back() reaches the root).
  void init(uint8_t bootScreen);
  void setHooks(const MenuEngineHooks &hooks) { hooks_ = hooks; }

  // ---- current screen ----
  uint8_t current() const { return stack_[depth_ - 1]; }
  const MenuScreenDef *def() const { return menuScreenDef(current()); }
  bool isList() const {
    const MenuScreenDef *d = def();
    return d && d->kind == SCREEN_KIND_LIST;
  }
  bool isPage() const {
    const MenuScreenDef *d = def();
    return d && d->kind == SCREEN_KIND_PARAM_PAGE;
  }
  bool isAction() const {
    const MenuScreenDef *d = def();
    return d && d->kind == SCREEN_KIND_ACTION;
  }
  // The ParamId of the open page (0 elsewhere).
  uint8_t activeParamId() const {
    const MenuScreenDef *d = def();
    return (d && d->kind == SCREEN_KIND_PARAM_PAGE) ? d->paramId : 0;
  }

  // ---- list cursor + scroll window ----
  uint8_t cursor() const { return cursor_; }
  uint8_t rowCount() const {
    const MenuScreenDef *d = def();
    return d ? d->rowCount : 0;
  }
  // Top row of the visible window (block scroll, clamped so the last rows
  // fill the window — the T41's (cursor/2)*2 rule with kVisibleRows).
  uint8_t firstVisible() const;
  uint8_t childOfRow(uint8_t row) const {
    return menuListChild(current(), row);
  }

  // ---- the ONE contract derivation (ported from deriveUiContract) ----
  UiContract contract() const;

  // Player lock: owned by ui() (UiContext), toggled here.
  bool isPlayerLocked() const { return ::ui().isPlayerLocked(); }

  // ---- navigation ----
  void open(uint8_t screenId, bool keepPlayerLock = false);
  void back();               // pop (no-op at the root)
  void goHome();             // [ROOT, bootScreen], player unlocked
  void setCursor(uint8_t c); // clamped to the list

  // ---- input events (return true when consumed) ----
  bool onEncoderTurn(uint8_t encoderIndex, long rawValue);
  bool onPress(uint8_t encoderIndex);
  bool onLongPress(uint8_t encoderIndex);
  bool onDoublePress(uint8_t encoderIndex);

private:
  uint8_t stack_[kMaxDepth] = {};
  uint8_t depth_ = 0;
  uint8_t cursor_ = 0;
  long prevEnc_[2] = {0, 0}; // last raw reader value per encoder
  uint8_t bootScreen_ = SCREEN_PLAYERS;
  MenuEngineHooks hooks_ = {};

  void transition(); // ui() identity + trackers + contractChanged hook
  void notifyClosed(uint8_t screenId);
  void notifyOpened(uint8_t screenId);

  // The scroll-window row count (the covenant's kVisibleRows). A function
  // (not an included constant) so the engine header stays free of the
  // drawing header; defined in MenuEngine.cpp.
  static int kVisibleRowsEnum();

  // Wrap-aware diff for a rollover encoder wrapped at 0..maxVal (the T41
  // UiContext wrapDiff, verbatim).
  static long wrapDiff(long value, long previous, long maxVal) {
    long diff = value - previous;
    if (diff > (maxVal + 1) / 2) {
      diff -= maxVal + 1;
    } else if (diff < -(maxVal + 1) / 2) {
      diff += maxVal + 1;
    }
    return diff;
  }

  static int clampInt(int v, int lo, int hi) {
    return v < lo ? lo : (v > hi ? hi : v);
  }
};

inline MenuEngine &menu() {
  static MenuEngine instance;
  return instance;
}

} // namespace ui
} // namespace nsg

#endif // NSG_UI_MENU_ENGINE_H