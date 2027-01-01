#ifndef NSG_UI_MENU_SCREENS_H
#define NSG_UI_MENU_SCREENS_H

// ============================================================
// MENU SCREENS — the target-side menu implementation (Phase 4).
//
// Registers the MenuEngine hooks (encoder-contract programming, player
// picks, page value edits, list-enter veto, action-screen behavior,
// screen open/close side effects), owns the screen state the engine
// delegates (patch slots, Samples browser levels, control-map editor
// steps, CV-mode editing, MIDI channel), and renders every screen into an
// OledCanvas through the display covenant.
//
// Entry points (called from main.cpp):
//   menuScreensInit()   — once, after the hardware facade is up.
//   menuScreensTick()   — every control-loop pass (~1 kHz).
//   menuScreensRender() — every display refresh (~33 ms), from the
//                         NervousSuperGirl display hook.
//
// Encoder-switch routing (Phase 4 decision): the menu owns the
// encoder-switch presses for navigation; a mapped control target fires
// only when the menu does not consume the press (ENC1_SW on a non-player
// screen -> its mapped target, e.g. auto-pan mode; on a player screen the
// press is the player lock). See uiEncoderPress().
// ============================================================

#include "OledCanvas.h"
#include "OledCovenant.h" // HwOverlayState

#include <stdint.h>

namespace nsg {
namespace ui {

// The hardware-parameter overlay state: armed by notifyHardwareParameter
// (main.cpp) on every hardware move, drawn by menuScreensRender() while the
// 2 s window is open.
HwOverlayState &uiHwOverlayState();

// Register the engine hooks + reset the screen state, bind the hardware
// encoder/switch callbacks and boot the menu at the Players screen. Call
// once after NervousSuperGirl::init() and the dispatcher registration.
void menuScreensInit();

// Per control-loop pass (~1 kHz): tick the transient state machines (X
// flash, clip spinner, overlay window, boot animation) and drive the
// non-blocking clip-load controller.
void menuScreensTick(uint32_t nowMs);

// Render the current screen + the always-on covenant zones (peak meter,
// player box, hardware overlay) into the canvas. Call from the display
// refresh hook (~33 ms).
void menuScreensRender(OledCanvas &c, uint32_t nowMs);

// Encoder-switch press routing (registered as the facade press callback):
// menu first, mapped control target only when the menu does not consume.
void uiEncoderPress(uint8_t index);

} // namespace ui
} // namespace nsg

#endif // NSG_UI_MENU_SCREENS_H