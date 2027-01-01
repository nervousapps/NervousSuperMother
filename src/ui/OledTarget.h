#ifndef NSG_UI_OLED_TARGET_H
#define NSG_UI_OLED_TARGET_H

// ============================================================
// OLED TARGET — the libDaisy SSD1306 I2C panel driver (Phase 4).
//
// The NervousSuperGirl panel is a 128x64 SSD1306-family OLED on I2C1
// PB8(SCL)/PB9(SDA) @ 0x3C — exactly libDaisy's SSD130xI2CTransport
// defaults. The driver keeps its own 1024-byte framebuffer in the SSD1306
// GDRAM layout (the canvas layout), diffs it against the previous frame and
// flushes only the dirty pages with DMA (non-blocking: the 1 kHz control
// loop never waits on the panel).
// ============================================================

#include "OledCanvas.h"

#include "daisy_seed.h"

#include <stdint.h>

namespace nsg {
namespace ui {

class OledTarget {
public:
  static OledTarget &instance();

  // Init the I2C peripheral + the SSD1306 controller. Call once after
  // hw.Init().
  void init(daisy::DaisySeed &hw);

  // Diff `canvas` against the presented frame and queue the dirty pages for
  // DMA flush. Call from the display-refresh cadence (~33 ms).
  void render(const OledCanvas &canvas);

  // Pump the DMA flush queue. Call from the control loop (cheap: returns
  // immediately when nothing is queued).
  void pump();

private:
  OledTarget() {}

  daisy::I2CHandle i2c_;
  uint8_t frame_[OledCanvas::kBufferSize]; // last presented frame
  uint8_t dirty_[OledCanvas::kPageCount];
  bool inited_ = false;
  // The DMA page packet lives in the D2 domain (DMA_BUFFER_MEM_SECTION) at
  // file scope in OledTarget.cpp — a section attribute on a class member is
  // not portable.
};

} // namespace ui
} // namespace nsg

#endif // NSG_UI_OLED_TARGET_H