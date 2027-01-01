#ifndef NSG_UI_OLED_CANVAS_H
#define NSG_UI_OLED_CANVAS_H

// ============================================================
// OLED CANVAS — the pure 128x64 1-bit drawing layer (Phase 4).
//
// The NervousSuperGirl panel display is a 128x64 SSD1306-family I2C OLED
// (Tayda A-7007 on I2C1 PB8/PB9 @ 0x3C — libDaisy's SSD130xI2CTransport
// defaults match the module wiring exactly). Everything the firmware draws
// renders into this canvas first; the target blit (src/ui/OledTarget.h)
// copies pages straight through to the panel.
//
// The buffer uses the SSD1306's own GDRAM layout so the blit is a memcpy:
// page-major, byte = buffer[x + (y/8)*128], bit (y%8) = the pixel (bit 0 =
// top of the 8-pixel page).
//
// Fonts follow libDaisy's FontDef convention (util/oled_fonts.h + the
// WriteChar loop in hid/disp/display.h): data[(ch-32)*height + row], each
// row a uint16 tested as (row << col) & 0x8000 — column 0 is bit 15 of the
// word, independent of the font width. libDaisy's Font_4x6/5x8/6x8/7x10/
// 11x18 link in directly (they are part of libdaisy.a).
//
// PURE: no libDaisy device code, no hardware — host-testable
// (test/test_oled_canvas). The only libDaisy include is the font struct
// header, which is plain data.
// ============================================================

#include "util/oled_fonts.h" // FontDef (pure data struct)

#include <stdint.h>
#include <string.h>

namespace nsg {
namespace ui {

class OledCanvas {
public:
  enum : uint16_t {
    kWidth = 128,
    kHeight = 64,
    kBufferSize = kWidth * kHeight / 8, // 1024 bytes
    kPageCount = kHeight / 8,           // 8 GDRAM pages
  };

  // A fresh canvas is blank (renderers draw over it; the target blit
  // diffs against the previous frame).
  OledCanvas() { clear(); }

  void clear() { memset(buf_, 0, sizeof(buf_)); }
  void fill(bool on) {
    memset(buf_, on ? 0xFF : 0x00, sizeof(buf_));
  }

  bool getPixel(uint16_t x, uint16_t y) const {
    if (x >= kWidth || y >= kHeight)
      return false;
    return (buf_[x + (y / 8) * kWidth] >> (y % 8)) & 1u;
  }

  void setPixel(uint16_t x, uint16_t y, bool on) {
    if (x >= kWidth || y >= kHeight)
      return;
    uint8_t &b = buf_[x + (y / 8) * kWidth];
    if (on)
      b |= (uint8_t)(1u << (y % 8));
    else
      b &= (uint8_t)~(1u << (y % 8));
  }

  // Lines / rectangles (all clipped at the canvas edge; w/h may overshoot).
  void hline(uint16_t x, uint16_t y, uint16_t w, bool on) {
    for (uint16_t i = 0; i < w; i++)
      setPixel((uint16_t)(x + i), y, on);
  }
  void vline(uint16_t x, uint16_t y, uint16_t h, bool on) {
    for (uint16_t i = 0; i < h; i++)
      setPixel(x, (uint16_t)(y + i), on);
  }
  void rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, bool on) {
    if (w == 0 || h == 0)
      return;
    hline(x, y, w, on);
    hline(x, (uint16_t)(y + h - 1), w, on);
    vline(x, y, h, on);
    vline((uint16_t)(x + w - 1), y, h, on);
  }
  void fillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, bool on) {
    for (uint16_t row = 0; row < h; row++)
      hline(x, (uint16_t)(y + row), w, on);
  }
  void invertRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
    for (uint16_t row = 0; row < h; row++)
      for (uint16_t i = 0; i < w; i++) {
        uint16_t px = (uint16_t)(x + i), py = (uint16_t)(y + row);
        if (px < kWidth && py < kHeight)
          setPixel(px, py, !getPixel(px, py));
      }
  }

  // ---- text (FontDef format, ASCII 32..126) ----

  static uint16_t textWidth(const FontDef &font, const char *s) {
    uint16_t w = 0;
    for (const char *p = s; *p; p++)
      w += font.FontWidth;
    return w;
  }

  // Draw `s` with its top-left at (x, y). Characters outside 32..126 and
  // pixels outside the canvas are skipped. Returns the pen x after the last
  // drawn character (layout aid).
  //
  // The per-pixel test is libDaisy's WriteChar rule verbatim:
  // (rowBits << col) & 0x8000 — column 0 lives in bit 15 of the word.
  static uint16_t drawText(OledCanvas &c, uint16_t x, uint16_t y,
                           const FontDef &font, const char *s, bool on) {
    for (const char *p = s; *p; p++) {
      uint8_t ch = (uint8_t)*p;
      if (ch >= 32 && ch <= 126) {
        const uint16_t *glyph = font.data + (ch - 32) * font.FontHeight;
        for (uint8_t row = 0; row < font.FontHeight; row++) {
          uint16_t bits = glyph[row];
          for (uint8_t col = 0; col < font.FontWidth; col++) {
            if ((bits << col) & 0x8000u)
              c.setPixel((uint16_t)(x + col), (uint16_t)(y + row), on);
          }
        }
      }
      x = (uint16_t)(x + font.FontWidth);
    }
    return x;
  }

  static void text(OledCanvas &c, uint16_t x, uint16_t y, const FontDef &font,
                   const char *s) {
    drawText(c, x, y, font, s, true);
  }

  // Right-aligned text: returns the left x (for layout).
  static uint16_t textRight(OledCanvas &c, uint16_t rightX, uint16_t y,
                            const FontDef &font, const char *s, bool on) {
    uint16_t x = (uint16_t)(rightX - textWidth(font, s) + 1);
    drawText(c, x, y, font, s, on);
    return x;
  }

  // Centered text within [x, x+w).
  static void textCenter(OledCanvas &c, uint16_t x, uint16_t y, uint16_t w,
                         const FontDef &font, const char *s, bool on) {
    uint16_t tw = textWidth(font, s);
    uint16_t sx = (uint16_t)(x + (w > tw ? (w - tw) / 2 : 0));
    drawText(c, sx, y, font, s, on);
  }

  // ---- raw buffer access (target blit + tests) ----

  const uint8_t *buffer() const { return buf_; }
  uint8_t *buffer() { return buf_; }

private:
  uint8_t buf_[kBufferSize];
};

} // namespace ui
} // namespace nsg

#endif // NSG_UI_OLED_CANVAS_H