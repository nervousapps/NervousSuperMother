#ifndef NSG_UI_MENU_SCREENS_H
#define NSG_UI_MENU_SCREENS_H

// ============================================================
// MENU SCREENS — the target-side menu implementation (Phase 4).
//
// Registers the MenuEngine hooks (encoder-contract programming, player
// picks, page value edits, action-screen behavior), owns the screen state
// the engine delegates (patch slots, Samples browser levels, control-map
// editor steps, CV-mode editing), and renders every screen into an
// OledCanvas through the display covenant.
// ============================================================

#include "OledCanvas.h"

#include <stdint.h>

namespace nsg {
namespace ui {

// Register the engine hooks + reset the screen state. Call once after
// menu().init().
void menuScreensInit();

// Per control-loop pass: tick the transient state machines (X flash,
// spinner, overlay window, boot animation) and the screen-level state
// (clip-load completion, patch chain). Call at ~1 kHz.
void menuScreensTick(uint32_t nowMs);

// Render the current screen + the always-on covenant zones (meter, player
// box, overlay) into the canvas. Call from the display-refresh cadence.
void menuScreensRender(OledCanvas &c, uint32_t nowMs);

} // namespace ui
} // namespace nsg

#endif // NSG_UI_MENU_SCREENS_H