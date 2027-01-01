#ifndef NSG_MUX_READER_H
#define NSG_MUX_READER_H

// ============================================================
// MUX READER — CD4052B scan for POT1-4 (Y common) + SLIDE1-4 (X common).
//
// The T41 MuxReader selected a 16-channel mux with 4 select lines, waited
// 1 ms for settling (10 nF wiper caps against up to ~25 kOhm of pot
// impedance make the RC settle slow), then read. The Seed3 panel uses a
// CD4052B: TWO commons (X = sliders, Y = pots) switched together by two
// select lines, 4 channels each. We drive the select lines from the control
// loop with the same 1 ms settle and read both commons per step — a full
// scan takes 4 ms, exactly the T41 cadence.
//
// libDaisy's built-in AdcChannelConfig::InitMux cycling is NOT used: it
// switches channels with no settling delay, which crosstalks on this RC.
// The two ADC commons run as plain continuous-DMA channels instead.
// ============================================================

#include "daisy_seed.h"
#include "InputTypes.h"
#include "PinMap.h"

#include <stdint.h>

namespace nsg {

class MuxReader {
public:
  static constexpr uint8_t NUM_CHANNELS = 4; // per common
  static constexpr uint32_t SETTLE_US = 1000; // ported from the T41 scan()
  // Ported hysteresis on the 12-bit T41 domain, scaled to 16-bit:
  // the T41 compared 12-bit counts with a band of 7 LSB.
  static constexpr float HYSTERESIS = 7.0f / 4095.0f;

  void init(daisy::AdcHandle *adc, daisy::GPIO *selA, daisy::GPIO *selB) {
    adc_ = adc;
    selA_ = selA;
    selB_ = selB;
    select(0);
  }

  // One scan step: select the next channel, then (after the caller's loop
  // cadence re-enters) read it. The T41 pattern: pre-select during the
  // previous interval, read on the next — this keeps the settle free.
  // We simply alternate select/read on successive calls at >= SETTLE_US
  // apart, which the 1 kHz control loop provides.
  void scan() {
    if (adc_ == nullptr)
      return;
    if (!settled_) {
      // A select was just written; give the RC time before reading.
      if (daisy::System::GetUs() - selectAtUs_ < SETTLE_US)
        return;
      settled_ = true;
      readBoth(current_);
      return;
    }
    // Advance to the next channel and pre-select it.
    current_ = (uint8_t)((current_ + 1) % NUM_CHANNELS);
    select(current_);
  }

  void setPotHandler(uint8_t potIndex, MuxControlChangeCallback fptr) {
    if (potIndex < NUM_CHANNELS)
      potCallbacks_[potIndex] = fptr;
  }
  void setSliderHandler(uint8_t sliderIndex, MuxControlChangeCallback fptr) {
    if (sliderIndex < NUM_CHANNELS)
      sliderCallbacks_[sliderIndex] = fptr;
  }

  float potValue(uint8_t potIndex) const {
    return (potIndex < NUM_CHANNELS) ? potValues_[potIndex] : 0.0f;
  }
  float sliderValue(uint8_t sliderIndex) const {
    return (sliderIndex < NUM_CHANNELS) ? sliderValues_[sliderIndex] : 0.0f;
  }

private:
  void select(uint8_t channel) {
    if (selA_ == nullptr || selB_ == nullptr)
      return;
    selA_->Write(channel & 0x01);
    selB_->Write((channel & 0x02) >> 1);
    selectAtUs_ = daisy::System::GetUs();
    settled_ = false;
  }

  void readBoth(uint8_t channel) {
    // YCOM = pots, XCOM = sliders (PinMap channel order).
    float pot = adc_->GetFloat(ANA_YCOM);
    float slider = adc_->GetFloat(ANA_XCOM);
    apply(channel, potValues_, potPrevious_, potCallbacks_, pot);
    apply(channel, sliderValues_, sliderPrevious_, sliderCallbacks_, slider);
  }

  static void apply(uint8_t ch, float *values, float *previous,
                    MuxControlChangeCallback *callbacks, float raw) {
    // Ported hysteresis: only move the latched value when the raw reading
    // leaves the band around it (kills the last-count dither).
    if (raw > values[ch] + HYSTERESIS || raw < values[ch] - HYSTERESIS)
      values[ch] = raw;
    if (values[ch] != previous[ch]) {
      if (callbacks[ch] != nullptr)
        callbacks[ch](ch, values[ch]);
      previous[ch] = values[ch];
    }
  }

  daisy::AdcHandle *adc_ = nullptr;
  daisy::GPIO *selA_ = nullptr;
  daisy::GPIO *selB_ = nullptr;
  uint8_t current_ = 0;
  bool settled_ = false;
  uint32_t selectAtUs_ = 0;
  float potValues_[NUM_CHANNELS] = {};
  float potPrevious_[NUM_CHANNELS] = {};
  float sliderValues_[NUM_CHANNELS] = {};
  float sliderPrevious_[NUM_CHANNELS] = {};
  MuxControlChangeCallback potCallbacks_[NUM_CHANNELS] = {};
  MuxControlChangeCallback sliderCallbacks_[NUM_CHANNELS] = {};
};

} // namespace nsg

#endif // NSG_MUX_READER_H
