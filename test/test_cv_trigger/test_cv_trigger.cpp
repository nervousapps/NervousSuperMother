// Host tests for the CV trigger core (src/CvTriggerCore.h): the inverted
// conditioned signal geometry (idle 2.2 V, gate pulls toward 0.55 V), the
// jack-millivolt threshold conversion, and the hysteresis + debounce edge
// detector (plan §3).

#include "CvTriggerCore.h"
#include "param_wiring_stubs.h"
#include "unity.h"

using namespace nsg;

void setUp() {}
void tearDown() {}

// The normalized ADC value for a given jack voltage (the conditioning math).
static float jack(float voltsAtJack) {
  return (CV_IDLE_ADC_VOLTS - CV_SLOPE_ADC_PER_JACK_V * voltsAtJack) / 3.3f;
}

void test_idle_jack_maps_to_2_2v() {
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 2.2f / 3.3f, jack(0.0f));
}

void test_five_volt_gate_maps_to_0_55v() {
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.55f / 3.3f, jack(5.0f));
}

void test_threshold_conversion_default_1500mv() {
  // 1500 mV at the jack -> 2.2 - 0.33*1.5 = 1.705 V -> 0.5167 normalized.
  float n = jackMillivoltsToAdcNormalized(1500);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.705f / 3.3f, n);
}

void test_threshold_conversion_clamps_high_jack_thresholds() {
  // A threshold above the ~6.67 V zero-crossing must clamp at 0 V, never
  // wrap negative (a +12 V-only detection would otherwise be impossible).
  TEST_ASSERT_EQUAL_FLOAT(0.0f, jackMillivoltsToAdcNormalized(10000));
}

void test_detector_asserts_after_debounce_below_threshold() {
  CvTriggerDetector d;
  d.threshold = jackMillivoltsToAdcNormalized(1500);
  float idle = jack(0.0f);
  float gate = jack(5.0f);
  TEST_ASSERT_EQUAL_INT32(0, d.update(idle, 0, 5));   // idle: nothing
  TEST_ASSERT_EQUAL_INT32(0, d.update(gate, 1, 5));   // candidate, not held
  TEST_ASSERT_EQUAL_INT32(+1, d.update(gate, 6, 5));  // held 5 ms -> assert
}

void test_detector_glitch_shorter_than_debounce_is_ignored() {
  CvTriggerDetector d;
  d.threshold = jackMillivoltsToAdcNormalized(1500);
  float idle = jack(0.0f);
  float gate = jack(5.0f);
  TEST_ASSERT_EQUAL_INT32(0, d.update(gate, 1, 5)); // candidate
  TEST_ASSERT_EQUAL_INT32(0, d.update(idle, 3, 5)); // back up: candidate drops
  TEST_ASSERT_EQUAL_INT32(0, d.update(idle, 100, 5));
}

void test_detector_releases_above_threshold_plus_hysteresis() {
  CvTriggerDetector d;
  d.threshold = jackMillivoltsToAdcNormalized(1500);
  float idle = jack(0.0f);
  float gate = jack(5.0f);
  TEST_ASSERT_EQUAL_INT32(0, d.update(gate, 0, 5));  // candidate arms
  TEST_ASSERT_EQUAL_INT32(+1, d.update(gate, 10, 5)); // held -> assert
  TEST_ASSERT_EQUAL_INT32(0, d.update(idle, 11, 5));  // release candidate
  TEST_ASSERT_EQUAL_INT32(-1, d.update(idle, 16, 5)); // held -> release
  // After the release, the idle level re-arms nothing (it IS the released
  // side); a new assert needs a fresh dip below the threshold.
  TEST_ASSERT_EQUAL_INT32(0, d.update(idle, 17, 5));
  TEST_ASSERT_EQUAL_INT32(0, d.update(gate, 18, 5));  // candidate arms
  TEST_ASSERT_EQUAL_INT32(+1, d.update(gate, 23, 5)); // held -> assert
}

void test_detector_full_gate_cycle() {
  CvTriggerDetector d;
  d.threshold = jackMillivoltsToAdcNormalized(1500);
  float idle = jack(0.0f);
  float gate = jack(5.0f);
  uint32_t t = 0;
  TEST_ASSERT_EQUAL_INT32(0, d.update(idle, t, 5));
  t += 10;
  TEST_ASSERT_EQUAL_INT32(0, d.update(gate, t, 5)); // candidate arms
  t += 10;
  TEST_ASSERT_EQUAL_INT32(+1, d.update(gate, t, 5)); // assert
  t += 10;
  TEST_ASSERT_EQUAL_INT32(0, d.update(idle, t, 5));  // release candidate
  t += 10;
  TEST_ASSERT_EQUAL_INT32(-1, d.update(idle, t, 5)); // release
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_idle_jack_maps_to_2_2v);
  RUN_TEST(test_five_volt_gate_maps_to_0_55v);
  RUN_TEST(test_threshold_conversion_default_1500mv);
  RUN_TEST(test_threshold_conversion_clamps_high_jack_thresholds);
  RUN_TEST(test_detector_asserts_after_debounce_below_threshold);
  RUN_TEST(test_detector_glitch_shorter_than_debounce_is_ignored);
  RUN_TEST(test_detector_releases_above_threshold_plus_hysteresis);
  RUN_TEST(test_detector_full_gate_cycle);
  return UNITY_END();
}
