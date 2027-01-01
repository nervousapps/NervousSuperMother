#ifndef NSG_CV_READER_H
#define NSG_CV_READER_H

// ============================================================
// CV READER — 4 CV jacks, role per settings (plan §3).
//
// CV_ROLE_CV:      continuous modulation — hysteresis-latched normalized
//                  value callback (the T41 CVReader semantics).
// CV_ROLE_TRIGGER: threshold edges — CvTriggerDetector (inverted signal,
//                  hysteresis + debounce) drives the gate callbacks; the
//                  dispatchers map gate-assert (logical rising) to the
//                  mapped action and gate-release to the complementary one
//                  (T41 trigger parity: falling jack edge = play).
// ============================================================

#include "CvTriggerCore.h"
#include "InputTypes.h"
#include "PinMap.h"
#include "Settings.h"

#include "daisy_seed.h"

#include <stdint.h>

namespace nsg {

class CVReader {
public:
  static constexpr uint8_t NUM_CVS = 4;

  void init(daisy::AdcHandle *adc) { adc_ = adc; }

  // Read all four jacks; call once per control-loop pass (1 kHz). The T41
  // round-robined one CV per 5 ms; all four at 1 kHz is strictly fresher.
  void update() {
    if (adc_ == nullptr)
      return;
    uint32_t now = daisy::System::GetNow();
    for (uint8_t i = 0; i < NUM_CVS; i++) {
      const float raw = adc_->GetFloat(ANA_CV1 + i);
      if (settings.getCvMode(i) == CV_ROLE_TRIGGER) {
        // Keep the detector's threshold live (the CV Mode page edits it).
        detectors_[i].threshold =
            jackMillivoltsToAdcNormalized(settings.getCvThresholdMv(i));
        int event = detectors_[i].update(raw, now, CV_TRIGGER_DEBOUNCE_MS);
        if (event > 0 && gateHandler_ != nullptr)
          gateHandler_(i, true);
        else if (event < 0 && gateHandler_ != nullptr)
          gateHandler_(i, false);
      } else {
        // Continuous: ported hysteresis on the 10-bit T41 band, scaled.
        if (raw > values_[i] + HYSTERESIS || raw < values_[i] - HYSTERESIS)
          values_[i] = raw;
        if (values_[i] != previous_[i]) {
          if (callbacks_[i] != nullptr)
            callbacks_[i](i, values_[i]);
          previous_[i] = values_[i];
        }
      }
    }
  }

  void setCvHandler(uint8_t cvIndex, CVChangeCallback fptr) {
    if (cvIndex < NUM_CVS)
      callbacks_[cvIndex] = fptr;
  }
  void setGateHandler(CVGateCallback fptr) { gateHandler_ = fptr; }

  float value(uint8_t cvIndex) const {
    return (cvIndex < NUM_CVS) ? values_[cvIndex] : 0.0f;
  }

private:
  // T41 CVReader hysteresis was 4 LSB of 10 bits; the readers run ~1 kHz.
  static constexpr float HYSTERESIS = 4.0f / 1023.0f;

  daisy::AdcHandle *adc_ = nullptr;
  float values_[NUM_CVS] = {};
  float previous_[NUM_CVS] = {};
  CvTriggerDetector detectors_[NUM_CVS];
  CVChangeCallback callbacks_[NUM_CVS] = {};
  CVGateCallback gateHandler_ = nullptr;
};

} // namespace nsg

#endif // NSG_CV_READER_H
