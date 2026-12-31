// Host tests for the pure gain smoother (src/GainSmoother.h): first-set
// snap, ramp convergence, overflow reporting (never drop silently).

#include <unity.h>

#include "GainSmoother.h"
// The native env builds src/ParametersFormat.cpp for every test (see
// platformio.ini build_src_filter); its fn pointers need the stubs.
#include "param_wiring_stubs.h"

void setUp(void) {}
void tearDown(void) {}

static void test_first_set_snaps(void) {
  TEST_ASSERT_TRUE(GainSmoother::set(100, 0.5f));
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.5f, GainSmoother::get(100));
}

static void test_ramp_converges_to_target(void) {
  GainSmoother::set(101, 0.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f, GainSmoother::get(101));

  // Retarget: the first read after set() is still the old value (the ramp
  // moves it on tick()).
  GainSmoother::set(101, 1.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f, GainSmoother::get(101));

  for (int i = 0; i < 100; i++) {
    GainSmoother::tick();
  }
  TEST_ASSERT_FLOAT_WITHIN(0.002f, 1.0f, GainSmoother::get(101));
}

static void test_ramp_is_monotonic_and_intermediate(void) {
  GainSmoother::set(102, 0.0f);
  GainSmoother::set(102, 1.0f);
  GainSmoother::tick();
  float v = GainSmoother::get(102);
  TEST_ASSERT_TRUE(v > 0.1f && v < 0.3f); // one alpha=0.2 step
  float prev = v;
  for (int i = 0; i < 5; i++) {
    GainSmoother::tick();
    v = GainSmoother::get(102);
    TEST_ASSERT_TRUE(v > prev); // keeps moving toward the target
    prev = v;
  }
}

static void test_snap_writes_immediately(void) {
  GainSmoother::snap(103, 0.75f);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.75f, GainSmoother::get(103));
  // A later set() ramps from the snapped value.
  GainSmoother::set(103, 0.0f);
  GainSmoother::tick();
  TEST_ASSERT_TRUE(GainSmoother::get(103) < 0.75f);
}

static void test_get_unused_key_is_zero(void) {
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f, GainSmoother::get(199));
}

static void test_retarget_does_not_add_entries(void) {
  uint8_t before = GainSmoother::count();
  GainSmoother::set(104, 0.1f);
  GainSmoother::set(104, 0.2f);
  GainSmoother::set(104, 0.3f);
  TEST_ASSERT_EQUAL_UINT8(before + 1, GainSmoother::count());
}

// Runs LAST: fills the remaining table slots, so no other test may run
// after it. (Earlier tests hold a few keys; the table is static.)
static void test_overflow_reports_instead_of_dropping(void) {
  uint8_t remaining = GainSmoother::MAX_ENTRIES - GainSmoother::count();
  uint16_t key = 200;
  for (uint8_t i = 0; i < remaining; i++) {
    TEST_ASSERT_TRUE(GainSmoother::set(key++, 0.5f));
  }
  TEST_ASSERT_EQUAL_UINT8(GainSmoother::MAX_ENTRIES, GainSmoother::count());
  // One slot short of full is the limit: the next distinct key is refused.
  TEST_ASSERT_FALSE(GainSmoother::set(key++, 0.5f));
  // ... and existing keys still update (no corruption).
  TEST_ASSERT_TRUE(GainSmoother::set(200, 0.9f));
  GainSmoother::tick();
  TEST_ASSERT_TRUE(GainSmoother::get(200) > 0.5f);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_first_set_snaps);
  RUN_TEST(test_ramp_converges_to_target);
  RUN_TEST(test_ramp_is_monotonic_and_intermediate);
  RUN_TEST(test_snap_writes_immediately);
  RUN_TEST(test_get_unused_key_is_zero);
  RUN_TEST(test_retarget_does_not_add_entries);
  // Overflow test last: it fills the static table.
  RUN_TEST(test_overflow_reports_instead_of_dropping);
  return UNITY_END();
}