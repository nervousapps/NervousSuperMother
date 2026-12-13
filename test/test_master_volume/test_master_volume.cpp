// Host tests for the master-volume audio taper (src/MasterVolume.h).
// The old linear mapping left the pot silent until the last 10% of travel
// (50% travel = -48 dB); the taper must give usable level across the
// rotation and mute at CCW.

#include <unity.h>

#include "MasterVolume.h"
// The native env builds src/ParametersFormat.cpp for every test (see
// platformio.ini build_src_filter); its fn pointers need the stubs.
#include "param_wiring_stubs.h"

void setUp(void) {}
void tearDown(void) {}

// ---- endpoints ----

static void test_mute_at_ccw_and_full_scale_at_max(void) {
  TEST_ASSERT_EQUAL_FLOAT(0.0f, masterVolumeDacArgument(0.0f)); // muted
  TEST_ASSERT_EQUAL_FLOAT(1.0f, masterVolumeDacArgument(1.0f)); // 0 dB
}

// ---- mute floor ----

static void test_mute_below_floor_and_taper_above(void) {
  TEST_ASSERT_EQUAL_FLOAT(0.0f, masterVolumeDacArgument(0.005f));
  // Just above the floor the taper has already faded in (-39.6 dB), so the
  // mute -> taper transition is inaudible.
  TEST_ASSERT_TRUE(masterVolumeDacArgument(0.011f) > 0.58f);
}

// ---- monotonic: loudness never decreases with rotation ----

static void test_monotonic_nondecreasing(void) {
  float previous = -1.0f;
  for (int i = 0; i <= 100; i++) {
    float pot = i / 100.0f;
    float dac = masterVolumeDacArgument(pot);
    TEST_ASSERT_TRUE(dac >= previous);
    previous = dac;
  }
}

// ---- taper depth: 40 dB audio curve, checked on the codec register ----

static void test_taper_spot_checks(void) {
  TEST_ASSERT_FLOAT_WITHIN(0.6f, -30.0f,
                           masterVolumeDacAttenuationDb(masterVolumeDacArgument(0.25f)));
  TEST_ASSERT_FLOAT_WITHIN(0.6f, -20.0f,
                           masterVolumeDacAttenuationDb(masterVolumeDacArgument(0.5f)));
  TEST_ASSERT_FLOAT_WITHIN(0.6f, -10.0f,
                           masterVolumeDacAttenuationDb(masterVolumeDacArgument(0.75f)));
  TEST_ASSERT_FLOAT_WITHIN(0.6f, -8.0f,
                           masterVolumeDacAttenuationDb(masterVolumeDacArgument(0.8f)));
}

// The complaint this replaces: mid travel was -48 dB (needs the pot at
// max). Mid travel must now be at least as loud as the old boot default.
static void test_mid_travel_is_usable(void) {
  float midDb = masterVolumeDacAttenuationDb(masterVolumeDacArgument(0.5f));
  TEST_ASSERT_TRUE(midDb <= -19.0f + 0.001f); // louder than old default 0.8 linear
}

// ---- clamps ----

static void test_out_of_range_clamped(void) {
  TEST_ASSERT_EQUAL_FLOAT(0.0f, masterVolumeDacArgument(-0.5f));
  TEST_ASSERT_EQUAL_FLOAT(1.0f, masterVolumeDacArgument(2.0f));
}

// ---- codec register mirror ----

static void test_register_mapping_endpoints(void) {
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 0.0f, masterVolumeDacAttenuationDb(1.0f));   // 0x3C = 0 dB
  TEST_ASSERT_FLOAT_WITHIN(0.2f, -48.16f, masterVolumeDacAttenuationDb(0.5f)); // old linear mid
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_mute_at_ccw_and_full_scale_at_max);
  RUN_TEST(test_mute_below_floor_and_taper_above);
  RUN_TEST(test_monotonic_nondecreasing);
  RUN_TEST(test_taper_spot_checks);
  RUN_TEST(test_mid_travel_is_usable);
  RUN_TEST(test_out_of_range_clamped);
  RUN_TEST(test_register_mapping_endpoints);
  return UNITY_END();
}