// OledTarget — the libDaisy SSD1306 I2C panel driver (target-only).
//
// The panel is a 128x64 SSD1306-family OLED on I2C1 PB8(SCL)/PB9(SDA)
// @ 0x3C — libDaisy's SSD130xI2CTransport defaults match the module wiring
// exactly. libDaisy ships a working driver (SSD130xI2c128x64Driver), but its
// I2C transport sends ONE byte per blocking transaction (SendData loops),
// which would block the 1 kHz control loop for tens of ms per frame. This
// driver keeps the same init sequence + GDRAM page protocol but batches each
// 128-pixel page into a single DMA transfer (TransmitDma), so the control
// loop never waits on the panel.
//
// The OledCanvas buffer is already in the SSD1306 GDRAM layout
// (buffer[x + (y/8)*128], bit y%8), so a page is a straight 128-byte copy.
//
// NOTE (Phase 5): verify on hardware — I2C address/pull-ups, the DMA page
// batching, and the init sequence. The plan defers real-module bring-up to
// Phase 5.

#include "OledTarget.h"

#include "sys/dma.h" // dsy_dma_init (defensive; hw.Init normally does it)

#include <string.h>

namespace nsg {
namespace ui {

using daisy::I2CHandle;
using daisy::Pin;
using daisy::PORTB;

static const uint16_t kI2cAddress = 0x3C;

// One page packet: three command pairs (page address + column address, each
// a 0x00 control byte + the command) followed by 128 data pairs (each a 0x40
// control byte + the pixel byte) — the SSD1306 reads the control+byte stream
// continuously, so a whole page goes out in one I2C transaction.
static const uint16_t kPagePacketSize = 6 + 2 * OledCanvas::kWidth; // 262

// Eight per-page DMA buffers in the D2 domain. DMA_BUFFER_MEM_SECTION places
// them in .sram1_bss, a cache-disabled section (sys/dma.h), so the DMA reads
// exactly what was written — no cache maintenance needed. One buffer per
// GDRAM page: pump() only refills a page's buffer after a later render()
// re-dirties it (>= 33 ms later); the DMA completes in well under that.
static uint8_t DMA_BUFFER_MEM_SECTION
    g_pageDma[OledCanvas::kPageCount][kPagePacketSize];

OledTarget &OledTarget::instance() {
  static OledTarget instance;
  return instance;
}

void OledTarget::init(daisy::DaisySeed &hw) {
  (void)hw; // the I2C peripheral is configured directly below
  if (inited_)
    return;

  // Defensive: ensure the DMA controller is up (hw.Init() normally does
  // this; double-init is harmless).
  dsy_dma_init();

  // I2C1 @ 1 MHz, master, SCL=PB8 / SDA=PB9 — libDaisy's SSD130xI2CTransport
  // defaults, which match the NervousSuperGirl panel wiring.
  I2CHandle::Config i2cCfg;
  i2cCfg.periph = I2CHandle::Config::Peripheral::I2C_1;
  i2cCfg.speed = I2CHandle::Config::Speed::I2C_1MHZ;
  i2cCfg.mode = I2CHandle::Config::Mode::I2C_MASTER;
  i2cCfg.pin_config.scl = Pin(PORTB, 8);
  i2cCfg.pin_config.sda = Pin(PORTB, 9);
  i2c_.Init(i2cCfg);

  // SSD1306 init sequence — libDaisy's SSD130xDriver::Init, 128x64 case,
  // sent as single-command blocking transactions (once at boot).
  auto cmd = [&](uint8_t c) {
    uint8_t b[2] = {0x00, c};
    i2c_.TransmitBlocking(kI2cAddress, b, 2, 1000);
  };
  cmd(0xAE);        // display off
  cmd(0xD5); cmd(0x80); // clock divide ratio / oscillator
  cmd(0xA8); cmd(0x3F); // multiplex ratio (64 rows)
  cmd(0xDA); cmd(0x12); // COM pins (alternative, no remap)
  cmd(0xD3); cmd(0x00); // display offset
  cmd(0x40);        // start line
  cmd(0xA6);        // normal display (not inverted)
  cmd(0xA4);        // output follows RAM
  cmd(0x8D); cmd(0x14); // charge pump on
  cmd(0xA1);        // segment remap (col 127 -> SEG0)
  cmd(0xC8);        // COM scan direction (remapped)
  cmd(0x81); cmd(0x8F); // contrast
  cmd(0xD9); cmd(0x25); // pre-charge period
  cmd(0xDB); cmd(0x34); // VCOM detect
  cmd(0xAF);        // display on

  memset(frame_, 0, sizeof(frame_));
  // Force a full first paint: the panel's power-on RAM is undefined.
  for (uint8_t p = 0; p < OledCanvas::kPageCount; p++)
    dirty_[p] = true;
  inited_ = true;
}

void OledTarget::render(const OledCanvas &canvas) {
  if (!inited_)
    return;
  const uint8_t *src = canvas.buffer();
  // Diff against the last presented frame; queue the changed pages. The
  // canvas layout IS the GDRAM layout, so a page is a 128-byte block.
  for (uint8_t p = 0; p < OledCanvas::kPageCount; p++) {
    const uint8_t *s = src + (uint16_t)p * OledCanvas::kWidth;
    uint8_t *d = frame_ + (uint16_t)p * OledCanvas::kWidth;
    if (memcmp(s, d, OledCanvas::kWidth) != 0) {
      memcpy(d, s, OledCanvas::kWidth);
      dirty_[p] = true;
    }
  }
}

void OledTarget::pump() {
  if (!inited_)
    return;
  for (uint8_t p = 0; p < OledCanvas::kPageCount; p++) {
    if (!dirty_[p])
      continue;
    dirty_[p] = false;

    uint8_t *buf = g_pageDma[p];
    // Page address + column address (column 0; a full page auto-increments).
    buf[0] = 0x00;
    buf[1] = (uint8_t)(0xB0 + p); // page p
    buf[2] = 0x00;
    buf[3] = 0x00; // column address low
    buf[4] = 0x00;
    buf[5] = 0x10; // column address high
    // 128 data bytes, each prefixed with the data control code (0x40).
    const uint8_t *page = frame_ + (uint16_t)p * OledCanvas::kWidth;
    for (uint16_t i = 0; i < OledCanvas::kWidth; i++) {
      buf[6 + 2 * i] = 0x40;
      buf[6 + 2 * i + 1] = page[i];
    }

    // Non-blocking: the job is queued and the control loop returns at once.
    i2c_.TransmitDma(kI2cAddress, buf, kPagePacketSize, nullptr, nullptr);
  }
}

} // namespace ui
} // namespace nsg