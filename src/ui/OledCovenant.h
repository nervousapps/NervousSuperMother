#ifndef NSG_UI_OLED_COVENANT_H
#define NSG_UI_OLED_COVENANT_H

// ============================================================
// OLED DISPLAY COVENANT — the 128x64 pixel rewrite of the T41 layout
// covenant (src/display_covenant.h), Phase 4.
//
// Every T41 concept is kept, re-expressed for the pixel grid:
//
//   x 118..127 : the dual peak meter, always (every screen), full height —
//                L bar x 119..121, R bar x 123..125, filled bottom-to-top
//   x 100..117, y 0..9 : the player-number spot (header right) — the digit
//                (inverted box when the player is locked); the clip-load
//                spinner, the "sample loaded" OK tick and the blocked-row
//                "X" flash all steal this spot, in that order of priority
//   x 0..3     : the left scrollbar (lists) — tube + proportional thumb,
//                the cell beside the selected line is BRACKETED (caps top
//                and bottom of the 8-px cell, thumb showing through)
//   y 0..9     : header — screen title (Font_6x8, x 4..99)
//   y 10..49   : content — 5 list rows of 8 px (Font_6x8, x 8..117; the
//                selected row is INVERTED — the pixel-native replacement for
//                the T41's "selected = uppercase"), or a parameter page's
//                big value + bar
//   y 50..63   : footer — status / value label (Font_4x6/6x8)
//   footer right (x ..117): the hardware-parameter overlay — the parameter's
//                3-letter label over its formatted value, right-aligned,
//                drawn on every screen while the 2 s window is armed
//
// The state machines (OK flash, blocked-row X flash, clip spinner, overlay
// window, boot animation) are pure and host-tested; the draw helpers render
// into an OledCanvas and never leave their zone.
// ============================================================

#include "OledCanvas.h"
#include "util/oled_fonts.h"

#include <stdint.h>
#include <string.h>

namespace nsg {
namespace ui {

// ---- covenant zone constants (the layout rules, in code) ----
enum CovenantZone : uint16_t {
  kMeterZoneX = 118,      // x >= 118: peak meter only
  kMeterBarLX = 119,      // L bar x 119..121
  kMeterBarRX = 123,      // R bar x 123..125
  kMeterBarW = 3,

  kPlayerBoxX = 100,      // player-number spot x 100..117, y 0..9
  kPlayerBoxY = 0,
  kPlayerBoxW = 18,
  kPlayerBoxH = 10,

  kScrollbarX = 0,        // scrollbar zone x 0..3 (lists only)
  kScrollbarW = 4,

  kTitleX = 4,            // header title
  kTitleY = 1,
  kTextMaxX = 99,         // text (title/rows/footer-left) never past x 99

  kContentX = 8,          // list rows / page content
  kContentY = 10,
  kContentW = 110,        // x 8..117 (meter starts at 118)
  kRowH = 8,
  kVisibleRows = 5,       // 5 rows of 8 px fill y 10..49
  kContentH = kVisibleRows * kRowH, // 40

  kFooterY = 50,          // footer band y 50..63

  kOverlayRightX = 117,   // HW overlay: right-aligned at x 117 ...
  kOverlayLabelY = 51,    // ... label y 51..56, value y 57..62 (Font_4x6)
  kOverlayValueY = 57,
};

// ---- hardware-parameter overlay window (2 s, every screen) ----
// When a hardware control (pot, slider, CV, encoder switch) moves a
// parameter, the change is echoed by the parameter's 3-letter label over its
// formatted value, right-aligned in the footer. Every hardware move re-arms
// the window; once it lapses without a move the block blanks out (the screen
// below redraws on the next pass).

#define HW_PARAM_OVERLAY_WIDTH 3
#define HW_PARAM_OVERLAY_MS 2000

struct HwOverlayState {
  char label[HW_PARAM_OVERLAY_WIDTH + 1];
  char value[HW_PARAM_OVERLAY_WIDTH + 1];
  bool active = false;
  uint32_t changedAtMs = 0;
};

// Copy at most 3 characters, space-padded (a shorter label leaves no stale
// glyph behind). Ported from the T41 hwParamOverlayText.
inline void hwParamOverlayText(char (&dst)[HW_PARAM_OVERLAY_WIDTH + 1],
                               const char *src) {
  memset(dst, ' ', HW_PARAM_OVERLAY_WIDTH);
  dst[HW_PARAM_OVERLAY_WIDTH] = '\0';
  if (!src)
    return;
  size_t n = 0;
  while (n < HW_PARAM_OVERLAY_WIDTH && src[n] != '\0')
    n++;
  memcpy(dst, src, n);
}

inline void hwOverlayArm(HwOverlayState &st, const char *label,
                         const char *value, uint32_t nowMs) {
  hwParamOverlayText(st.label, label);
  hwParamOverlayText(st.value, value);
  st.active = true;
  st.changedAtMs = nowMs;
}

inline void hwOverlayClear(HwOverlayState &st) { st.active = false; }

// True while the overlay owns the footer-right block.
inline bool hwOverlayVisible(const HwOverlayState &st, uint32_t nowMs) {
  if (!st.active)
    return false;
  // Unsigned subtraction: millis() rollover is safe here.
  if ((nowMs - st.changedAtMs) >= HW_PARAM_OVERLAY_MS) {
    // Lapsed: the block blanks (the caller clears active on the next arm
    // attempt; visibility is already false).
    return false;
  }
  return true;
}

// ---- "sample loaded" confirmation: OK tick at the player-number spot ----
// Ported from the T41 OkFlashState: two flashes at the spot, in place of the
// player number (the spinner owns the spot during the load itself).

struct OkFlashState {
  bool active = false;
  bool glyphOn = false;
  uint8_t flashesDone = 0;
  uint32_t lastToggleMs = 0;
};

inline void okFlashStart(OkFlashState &st, uint32_t nowMs) {
  st.active = true;
  st.glyphOn = true;
  st.flashesDone = 0;
  st.lastToggleMs = nowMs;
}

inline void okFlashStop(OkFlashState &st) { st.active = false; }

inline bool okFlashActive(const OkFlashState &st) { return st.active; }

// True on the ON half-cycles: the tick is drawn, the player number is not.
inline bool okFlashVisible(const OkFlashState &st) {
  return st.active && st.glyphOn;
}

inline void okFlashTick(OkFlashState &st, uint32_t nowMs) {
  if (!st.active)
    return;
  if ((nowMs - st.lastToggleMs) < 150)
    return;
  st.lastToggleMs = nowMs;
  st.glyphOn = !st.glyphOn;
  if (!st.glyphOn && ++st.flashesDone >= 2)
    st.active = false;
}

// ---- blocked-row / no-player "X" flash ----
// 3 flashes at the player-number spot, 200 ms per half-cycle (the T41 had
// two copies of this — the Samples menu's no-player flash and the Players
// list's blocked-row flash; one state machine serves both).

struct XFlashState {
  bool active = false;
  bool glyphOn = false;
  uint8_t flashesDone = 0;
  uint32_t lastToggleMs = 0;
};

inline void xFlashStart(XFlashState &st, uint32_t nowMs) {
  st.active = true;
  st.glyphOn = true;
  st.flashesDone = 0;
  st.lastToggleMs = nowMs;
}

inline void xFlashStop(XFlashState &st) { st.active = false; }

inline bool xFlashActive(const XFlashState &st) { return st.active; }
inline bool xFlashVisible(const XFlashState &st) {
  return st.active && st.glyphOn;
}

inline void xFlashTick(XFlashState &st, uint32_t nowMs) {
  if (!st.active)
    return;
  if ((nowMs - st.lastToggleMs) < 200)
    return;
  st.lastToggleMs = nowMs;
  st.glyphOn = !st.glyphOn;
  if (!st.glyphOn && ++st.flashesDone >= 3)
    st.active = false;
}

// ---- clip-load spinner ----
// 4 frames, 100 ms per frame, at the player-number spot while a clip loads.

struct SpinnerState {
  bool active = false;
  uint8_t frame = 0;
  uint32_t lastStepMs = 0;
};

inline void spinnerStart(SpinnerState &st, uint32_t nowMs) {
  st.active = true;
  st.frame = 0;
  st.lastStepMs = nowMs;
}

inline void spinnerStop(SpinnerState &st) { st.active = false; }

inline void spinnerTick(SpinnerState &st, uint32_t nowMs) {
  if (!st.active)
    return;
  if ((nowMs - st.lastStepMs) < 100)
    return;
  st.lastStepMs = nowMs;
  st.frame = (uint8_t)((st.frame + 1) & 3);
}

// ---- boot animation (pixel rebuild) ----
// The T41 boot animation is reborn as a reveal: the product name sweeps in
// character by character over kBootRevealMs, holds briefly, then the engine
// hands over to the menu. Pure state machine; the renderer (MenuScreens)
// draws it.

#define BOOT_TEXT "NervousSuperGirl"
#define BOOT_REVEAL_MS 800
#define BOOT_HOLD_MS 500
#define BOOT_TOTAL_MS (BOOT_REVEAL_MS + BOOT_HOLD_MS)

struct BootAnimState {
  bool active = false;
  uint32_t startedAtMs = 0;
};

inline void bootAnimStart(BootAnimState &st, uint32_t nowMs) {
  st.active = true;
  st.startedAtMs = nowMs;
}

// Characters revealed so far (0..strlen(BOOT_TEXT)).
inline uint8_t bootAnimRevealed(const BootAnimState &st, uint32_t nowMs) {
  if (!st.active)
    return 0;
  uint32_t elapsed = nowMs - st.startedAtMs;
  if (elapsed >= BOOT_REVEAL_MS)
    return (uint8_t)strlen(BOOT_TEXT);
  return (uint8_t)(elapsed * strlen(BOOT_TEXT) / BOOT_REVEAL_MS);
}

inline bool bootAnimDone(const BootAnimState &st, uint32_t nowMs) {
  return !st.active || (nowMs - st.startedAtMs) >= BOOT_TOTAL_MS;
}

// ============================================================
// DRAW HELPERS — each stays inside its zone.
// ============================================================

// ---- dual peak meter: x 118..127 only, full height, bottom-to-top ----
inline void drawPeakMeter(OledCanvas &c, uint8_t leftPercent,
                          uint8_t rightPercent) {
  if (leftPercent > 100)
    leftPercent = 100;
  if (rightPercent > 100)
    rightPercent = 100;

  uint16_t leftH = (uint16_t)((uint16_t)leftPercent * OledCanvas::kHeight / 100);
  uint16_t rightH =
      (uint16_t)((uint16_t)rightPercent * OledCanvas::kHeight / 100);

  // Bars grow from the bottom edge.
  if (leftH > 0)
    c.fillRect(kMeterBarLX, (uint16_t)(OledCanvas::kHeight - leftH),
               kMeterBarW, leftH, true);
  if (rightH > 0)
    c.fillRect(kMeterBarRX, (uint16_t)(OledCanvas::kHeight - rightH),
               kMeterBarW, rightH, true);
}

// ---- left scrollbar: x 0..3, tube + proportional thumb, bracketed
// selection cell. `cursorRow` is the display row (0..kVisibleRows-1) that
// currently holds the selected line, or -1 for no bracket. The bracket caps
// the 8-px cell top and bottom and the thumb shows through when it shares
// the cell (the T41 bracket rule, pixel-native).
inline void drawListScrollbar(OledCanvas &c, int index, int count,
                              int cursorRow = -1) {
  if (count <= 0)
    return;

  const uint16_t zoneY = kContentY;
  const uint16_t zoneH = kContentH;
  const uint16_t x = kScrollbarX;
  const uint16_t w = kScrollbarW;

  // Tube: 2-px vertical line down the zone.
  c.vline((uint16_t)(x + 1), zoneY, zoneH, true);
  c.vline((uint16_t)(x + 2), zoneY, zoneH, true);

  // Thumb: 4-px-wide block, height proportional to the visible fraction.
  uint16_t thumbH = (uint16_t)(zoneH * 2 / (count > 0 ? count : 1));
  if (thumbH < 6)
    thumbH = 6;
  if (thumbH > zoneH)
    thumbH = zoneH;
  int thumbTop =
      (count <= 1) ? 0 : (int)((long)(zoneH - thumbH) * index) / (count - 1);
  if (thumbTop < 0)
    thumbTop = 0;
  if (thumbTop > (int)(zoneH - thumbH))
    thumbTop = (int)(zoneH - thumbH);
  c.fillRect(x, (uint16_t)(zoneY + thumbTop), w, thumbH, true);

  // Bracketed selection cell: caps at the top and bottom of the selected
  // line's 8-px cell; the thumb shows through when it shares the cell.
  if (cursorRow >= 0 && cursorRow < (int)kVisibleRows) {
    uint16_t cellY = (uint16_t)(zoneY + cursorRow * kRowH);
    c.hline(x, cellY, w, true);
    c.hline(x, (uint16_t)(cellY + kRowH - 1), w, true);
  }
}

// ---- player number at the player-box spot ----
// The digit 1-8 (Font_7x10), right-aligned in the box; inverted (filled box
// + dark digit) while the player is locked.
inline void drawPlayerNumber(OledCanvas &c, uint8_t playerIndex,
                             bool locked) {
  char digit[2] = {(char)('1' + playerIndex), '\0'};
  if (locked) {
    c.fillRect(kPlayerBoxX, kPlayerBoxY, kPlayerBoxW, kPlayerBoxH, true);
    uint16_t tw = Font_7x10.FontWidth;
    OledCanvas::drawText(
        c, (uint16_t)(kPlayerBoxX + kPlayerBoxW - tw - 1),
        (uint16_t)(kPlayerBoxY + (kPlayerBoxH - Font_7x10.FontHeight) / 2),
        Font_7x10, digit, false);
  } else {
    uint16_t tw = Font_7x10.FontWidth;
    OledCanvas::drawText(
        c, (uint16_t)(kPlayerBoxX + kPlayerBoxW - tw - 1),
        (uint16_t)(kPlayerBoxY + (kPlayerBoxH - Font_7x10.FontHeight) / 2),
        Font_7x10, digit, true);
  }
}

// ---- the spot's occupants, in priority order (caller decides which) ----

// Clip-load spinner: 4 rotating bar frames inside the player box.
inline void drawSpinner(OledCanvas &c, const SpinnerState &st) {
  uint16_t cx = (uint16_t)(kPlayerBoxX + kPlayerBoxW / 2);
  uint16_t cy = (uint16_t)(kPlayerBoxY + kPlayerBoxH / 2);
  // Frames: vertical, diagonal, horizontal, diagonal (mirrored).
  switch (st.frame & 3) {
  case 0:
    c.vline(cx, (uint16_t)(cy - 4), 8, true);
    break;
  case 1:
    for (uint16_t i = 0; i < 6; i++)
      c.setPixel((uint16_t)(cx - 3 + i), (uint16_t)(cy - 3 + i), true);
    break;
  case 2:
    c.hline((uint16_t)(cx - 4), cy, 8, true);
    break;
  default:
    for (uint16_t i = 0; i < 6; i++)
      c.setPixel((uint16_t)(cx - 3 + i), (uint16_t)(cy + 3 - i), true);
    break;
  }
}

// OK tick (check mark) inside the player box — the "sample loaded" flash.
inline void drawOkCheck(OledCanvas &c) {
  uint16_t x0 = (uint16_t)(kPlayerBoxX + 5);
  uint16_t y0 = (uint16_t)(kPlayerBoxY + 2);
  // Short arm down-right, long arm up-right (the T41 check, pixel version).
  for (uint16_t i = 0; i < 3; i++)
    c.setPixel((uint16_t)(x0 + i), (uint16_t)(y0 + 3 + i), true);
  for (uint16_t i = 0; i < 7; i++)
    c.setPixel((uint16_t)(x0 + 3 + i), (uint16_t)(y0 + 6 - i), true);
}

// Blocked-row / no-player "X" inside the player box.
inline void drawXFlash(OledCanvas &c) {
  uint16_t x0 = (uint16_t)(kPlayerBoxX + 6);
  uint16_t y0 = (uint16_t)(kPlayerBoxY + 2);
  for (uint16_t i = 0; i < 6; i++) {
    c.setPixel((uint16_t)(x0 + i), (uint16_t)(y0 + i), true);
    c.setPixel((uint16_t)(x0 + 5 - i), (uint16_t)(y0 + i), true);
  }
}

// ---- hardware-parameter overlay: footer right, label over value ----
inline void drawHwOverlay(OledCanvas &c, const HwOverlayState &st) {
  OledCanvas::textRight(c, kOverlayRightX, kOverlayLabelY, Font_4x6, st.label,
                        true);
  OledCanvas::textRight(c, kOverlayRightX, kOverlayValueY, Font_4x6, st.value,
                        true);
}

// ---- value / pan bars (parameter pages) ----
// Track: top+bottom rails across [x, x+w). Thumb: a filled 4-px vertical bar
// at the percent position (T41 semantics: the thumb moves one pixel at a
// time across the track). Pan uses the center-origin variant: 0 = full
// left, 50 = center, 100 = full right.

inline void drawValueBar(OledCanvas &c, uint8_t percent, uint16_t x,
                         uint16_t y, uint16_t w, uint16_t h = 8) {
  if (percent > 100)
    percent = 100;
  c.hline(x, y, w, true);
  c.hline(x, (uint16_t)(y + h - 1), w, true);

  uint16_t pos = (uint16_t)((uint16_t)percent * (w - 4) / 100);
  c.fillRect((uint16_t)(x + pos), y, 4, h, true);
}

inline void drawPanBar(OledCanvas &c, uint8_t percent, uint16_t x, uint16_t y,
                       uint16_t w, uint16_t h = 8) {
  if (percent > 100)
    percent = 100;
  c.hline(x, y, w, true);
  c.hline(x, (uint16_t)(y + h - 1), w, true);
  // Center marker + thumb from the center.
  uint16_t cx = (uint16_t)(x + w / 2);
  c.vline(cx, y, h, true);
  uint16_t half = (uint16_t)(w / 2 - 4);
  uint16_t pos = (percent >= 50)
                     ? (uint16_t)(cx + (uint16_t)((uint16_t)(percent - 50) * half / 50))
                     : (uint16_t)(cx - (uint16_t)((uint16_t)(50 - percent) * half / 50));
  c.fillRect(pos, y, 4, h, true);
}

// ---- list rows ----
// Row `slot` (0..kVisibleRows-1) at its zone position; the selected row is
// inverted (filled band + dark text) — the pixel-native "selected" treatment.
inline void drawListRow(OledCanvas &c, uint8_t slot, const char *text,
                        bool selected) {
  uint16_t y = (uint16_t)(kContentY + slot * kRowH);
  if (selected) {
    c.fillRect((uint16_t)(kContentX - 2), y,
               (uint16_t)(kContentW + 2), kRowH, true);
    OledCanvas::drawText(c, kContentX, y, Font_6x8, text, false);
  } else {
    OledCanvas::text(c, kContentX, y, Font_6x8, text);
  }
}

// ---- header title ----
inline void drawTitle(OledCanvas &c, const char *title) {
  OledCanvas::text(c, kTitleX, kTitleY, Font_6x8, title);
}

// ---- footer status line ----
inline void drawFooterStatus(OledCanvas &c, const char *text) {
  OledCanvas::text(c, kTitleX, (uint16_t)(kFooterY + 3), Font_6x8, text);
}

} // namespace ui
} // namespace nsg

#endif // NSG_UI_OLED_COVENANT_H