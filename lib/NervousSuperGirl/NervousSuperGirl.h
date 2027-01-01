#ifndef NERVOUS_SUPER_GIRL_H
#define NERVOUS_SUPER_GIRL_H

// ============================================================
// NERVOUSSUPERGIRL — hardware I/O singleton (Daisy Seed3).
//
// The port of the T41 NervousSuperMother facade: same shape, same callback
// seams, same units. What changed with the hardware:
//   - 15-channel 4-line mux -> CD4052B (2 select lines, X/Y commons; 4+4)
//   - 3 switches + 2 buttons + 2 triggers -> gone; the 2 encoder switches
//     take over (control map entries 12-13), CVs cover trigger roles
//   - ADC counts -> normalized floats end to end
// The scanner runs at ~1 kHz from the control loop; everything is polled
// every pass (fresh enough that the T41's round-robin interleave is gone).
// The display refresh hook keeps the T41's 33 ms cadence for Phase 4.
// ============================================================

#include "CVReader.h"
#include "EncoderReader.h"
#include "InputTypes.h"
#include "MuxReader.h"
#include "PinMap.h"
#include "VolumeReader.h"

#include "daisy_seed.h"

#include <stdint.h>

namespace nsg {

class NervousSuperGirl {
public:
  static NervousSuperGirl *getInstance();
  ~NervousSuperGirl();

  // Configure + start the ADC and GPIOs. Call once from setup(), after
  // DaisySeed::Init(). `adcCfg` is owned by the caller (static storage).
  void init(daisy::DaisySeed &hw, daisy::AdcChannelConfig *adcCfg);

  // One control-loop pass: mux scan step, CV/volume/encoder polling and
  // the display-refresh cadence. Call at ~1 kHz from the main loop.
  void update();

  // ---- handler registration (the T41 facade seams) ----
  // controlIndex 0-3 = POT1-4, 4-7 = SLIDE1-4 (control-map inventory order)
  void setHandleMuxControlChange(uint8_t controlIndex, MuxControlChangeCallback fptr);
  void setHandleCVChange(uint8_t cvIndex, CVChangeCallback fptr);
  // Logical gate edges for CVs in trigger role (true = asserted).
  void setHandleCVGate(CVGateCallback fptr);
  void setHandleVolChange(VolChangeCallback fptr);
  void setHandleEncoderChange(uint8_t index, EncoderChangeCallback fptr);
  // Debounced state seam for the encoder switches (the control-map
  // dispatcher; the menu layer uses press/long-press instead).
  void setHandleSwitchChange(uint8_t index, SwitchChangeCallback fptr);
  void setHandlePress(uint8_t index, PressCallback fptr);
  void setHandleLongPress(uint8_t index, LongPressCallback fptr);
  void setHandleDoublePress(uint8_t index, DoublePressCallback fptr);

  // ---- encoder contract (the menu layer programs these; Phase 4) ----
  // Same units as the T41 facade: detents (the readers encode ×4 raw).
  void updateEncodeursMaxValue(uint8_t index, long encoderMax);
  void updateEncodeursValue(uint8_t index, long encoderValue);

  // Display refresh hook (renderDisplayOverlay in Phase 4; the T41 called
  // it every 33 ms from update()).
  void setCustomDisplayRefresh(void (*fptr)());

  // Reader access for values the UI reads directly (e.g. master volume
  // restore, control-map editor live views).
  MuxReader &mux() { return muxReader_; }
  CVReader &cv() { return cvReader_; }
  VolumeReader &volume() { return volumeReader_; }

private:
  NervousSuperGirl();

  static NervousSuperGirl *instance;

  daisy::DaisySeed *hw_ = nullptr;
  daisy::GPIO muxSelA_;
  daisy::GPIO muxSelB_;

  MuxReader muxReader_;
  CVReader cvReader_;
  VolumeReader volumeReader_;
  EncoderReader encoderReader_;

  void (*displayRefresh_)(void) = nullptr;
  uint32_t lastDisplayAt_ = 0;
  static constexpr uint32_t DISPLAY_INTERVAL_MS = 33; // the T41 cadence
};

// Instance pre-init — defined in NervousSuperGirl.cpp
inline NervousSuperGirl *NervousSuperGirl::getInstance() {
  if (!instance)
    instance = new NervousSuperGirl;
  return instance;
}

} // namespace nsg

#endif // NERVOUS_SUPER_GIRL_H
