#ifndef NSG_VOLUME_READER_H
#define NSG_VOLUME_READER_H

// ============================================================
// VOLUME READER — the master volume pot (VOL, ADC6/PC4).
//
// The T41 fed the pot through ResponsiveAnalogRead; here a light EMA keeps
// the pot quiet while staying responsive, and the change gate (a ~1/2 LSB
// of 10 bits dead band) matches the T41 callback cadence.
// ============================================================

#include "InputTypes.h"
#include "PinMap.h"

#include "daisy_seed.h"

#include <stdint.h>

namespace nsg {

class VolumeReader {
public:
  void init(daisy::AdcHandle *adc) { adc_ = adc; }

  void update() {
    if (adc_ == nullptr)
      return;
    const float raw = adc_->GetFloat(ANA_VOL);
    // EMA: 1/4 new per update at ~1 kHz — settles in ~12 ms, no zipper.
    value_ += (raw - value_) * 0.25f;
    if (value_ != previous_) {
      if (value_ > previous_ + DEAD_BAND || value_ < previous_ - DEAD_BAND) {
        previous_ = value_;
        if (callback_ != nullptr)
          callback_(value_);
      }
    }
  }

  void setHandler(VolChangeCallback fptr) { callback_ = fptr; }
  float value() const { return value_; }

private:
  static constexpr float DEAD_BAND = 1.0f / 1023.0f;

  daisy::AdcHandle *adc_ = nullptr;
  VolChangeCallback callback_ = nullptr;
  float value_ = 0.0f;
  float previous_ = -1.0f; // -1 = uninitialized (fires on the first read)
};

} // namespace nsg

#endif // NSG_VOLUME_READER_H
