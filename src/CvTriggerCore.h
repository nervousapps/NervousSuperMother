#ifndef NSG_CV_TRIGGER_CORE_H
#define NSG_CV_TRIGGER_CORE_H

// ============================================================
// CV TRIGGER CORE — pure threshold/hysteresis/debounce detector.
//
// Plan §3: each CV jack has a persisted role (continuous CV or trigger).
// In trigger role the conditioned signal is INVERTED and compressed:
//   jack 0 V   -> ADC 2.2 V (idle, high)
//   jack +5 V  -> ADC 0.55 V (gate asserted)
//   jack +12 V -> ADC ~0 V (clips)
//   (V_adc = 2.2 - 0.33 * V_jack, op-amp rails at 0/3.3 V)
// so a gate asserts when the ADC voltage falls BELOW the threshold and
// releases when it rises back above threshold + hysteresis.
//
// Thresholds are persisted at the JACK in millivolts (settings
// cvThresholdMv, default 1500 mV); the caller converts with
// jackMillivoltsToAdcNormalized(). Phase 5 calibrates.
// ============================================================

#include <stdint.h>

namespace nsg {

// ADC-domain geometry of the conditioning network (see header comment).
constexpr float CV_IDLE_ADC_VOLTS = 2.2f;   // jack open / 0 V
constexpr float CV_SLOPE_ADC_PER_JACK_V = 0.33f; // dV_adc / dV_jack

// Convert a persisted jack threshold (millivolts) to ADC-normalized 0..1.
// The mapping is inverted; clamped into the ADC's 0..3.3 V range.
inline float jackMillivoltsToAdcNormalized(uint16_t jackMv) {
  float vAdc = CV_IDLE_ADC_VOLTS - CV_SLOPE_ADC_PER_JACK_V * (jackMv / 1000.0f);
  if (vAdc < 0.0f)
    vAdc = 0.0f;
  else if (vAdc > 3.3f)
    vAdc = 3.3f;
  return vAdc / 3.3f;
}

// Hysteresis band (normalized; ~0.1 V on the 3.3 V ADC range) and the
// debounce time both edges must hold for.
constexpr float CV_TRIGGER_HYSTERESIS = 0.1f / 3.3f;
constexpr uint32_t CV_TRIGGER_DEBOUNCE_MS = 5;

struct CvTriggerDetector {
  bool gate = false;       // logical state: true = asserted (ADC low)
  uint32_t pendingAt = 0;  // when the candidate edge was first seen
  bool pending = false;

  // Feed one sample + timestamp (ms). Returns:
  //   +1 logical rising edge  (gate asserted — ADC fell below threshold)
  //   -1 logical falling edge (gate released — ADC rose above threshold + hyst)
  //    0 no change
  // A candidate edge must survive `debounceMs` on the far side of the
  // threshold before it is reported (the T41 TriggerReader's debounce).
  int update(float normalized, uint32_t nowMs, uint32_t debounceMs) {
    // The far side of the threshold, for the CURRENT state: gate released
    // (false) fires a rising candidate while ADC stays low; gate asserted
    // (true) fires a falling candidate while ADC stays high.
    const bool candidate = gate ? (normalized >= threshold + CV_TRIGGER_HYSTERESIS)
                                : (normalized <= threshold);
    int event = 0;

    if (pending) {
      if (!candidate) {
        pending = false; // did not hold — re-arm from the current state
      } else if (nowMs - pendingAt >= debounceMs) {
        gate = !gate;
        pending = false;
        event = gate ? +1 : -1;
      }
    } else if (candidate) {
      pending = true;
      pendingAt = nowMs;
    }
    return event;
  }

  // Threshold in ADC-normalized units (from jackMillivoltsToAdcNormalized).
  float threshold = jackMillivoltsToAdcNormalized(1500);
};

} // namespace nsg

#endif // NSG_CV_TRIGGER_CORE_H
