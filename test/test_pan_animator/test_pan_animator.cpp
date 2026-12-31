// Host tests for the pure auto-pan animator (src/PanAnimator.h): park /
// restore, spatial sweep bounds, random re-pick schedule, interval mapping.

#include <unity.h>
#include <math.h>
#include <string.h>

#include "PanAnimator.h"
// The native env builds src/ParametersFormat.cpp for every test (see
// platformio.ini build_src_filter); its fn pointers need the stubs.
#include "param_wiring_stubs.h"

void setUp(void) {}
void tearDown(void) {}

static uint8_t fixedRand() {
  return 100; // 100/255 travel
}

static void fillStored(float out[NB_PLAYERS], float v) {
  for (int p = 0; p < NB_PLAYERS; p++)
    out[p] = v;
}

// ---- helpers under test ----

static void test_swing_bounds_and_center(void) {
  // sweep 0.5 -> exactly the center, for any center.
  for (float c = 0.0f; c <= 1.0f; c += 0.1f) {
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, c, panSwing(c, 0.5f));
  }
  // The swing never leaves [min(c, 1-c)*2 ... ] rails: full travel around
  // the center is bounded by the closer rail.
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f, panSwing(0.0f, 0.0f));
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.0f, panSwing(1.0f, 1.0f));
  // center 0.1: range is [0, 0.2]
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f, panSwing(0.1f, 0.0f));
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.2f, panSwing(0.1f, 1.0f));
  // center 0.5: full [0, 1]
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f, panSwing(0.5f, 0.0f));
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.0f, panSwing(0.5f, 1.0f));
}

static void test_random_interval_mapping(void) {
  TEST_ASSERT_EQUAL_UINT32(4000u, panRandomIntervalMs(0.0f));
  TEST_ASSERT_EQUAL_UINT32(150u, panRandomIntervalMs(1.0f));
  TEST_ASSERT_EQUAL_UINT32(2075u, panRandomIntervalMs(0.5f));
}

// ---- animator behavior ----

static void test_speed_zero_parks_and_idles(void) {
  PanAnimator anim;
  float stored[NB_PLAYERS], pans[NB_PLAYERS];
  fillStored(stored, 0.3f);
  memset(pans, 0, sizeof(pans));

  // Already parked at boot: no change.
  TEST_ASSERT_FALSE(anim.update(1000, 0.0f, false, stored, pans, fixedRand));
  TEST_ASSERT_TRUE(anim.restored());

  // Run the animation, then stop: it parks back on the stored pans once.
  TEST_ASSERT_TRUE(anim.update(2000, 0.5f, false, stored, pans, fixedRand));
  TEST_ASSERT_FALSE(anim.restored());
  pans[0] = 0.9f; // dirty the output
  TEST_ASSERT_TRUE(anim.update(3000, 0.0f, false, stored, pans, fixedRand));
  TEST_ASSERT_TRUE(anim.restored());
  for (int p = 0; p < NB_PLAYERS; p++) {
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.3f, pans[p]);
  }
  // Idle afterwards.
  TEST_ASSERT_FALSE(anim.update(4000, 0.0f, false, stored, pans, fixedRand));
}

static void test_first_tick_seeds_to_stored_pans(void) {
  PanAnimator anim;
  float stored[NB_PLAYERS], pans[NB_PLAYERS];
  fillStored(stored, 0.42f);
  memset(pans, 0, sizeof(pans));

  TEST_ASSERT_TRUE(anim.update(1000, 0.5f, false, stored, pans, fixedRand));
  for (int p = 0; p < NB_PLAYERS; p++) {
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.42f, pans[p]);
  }
}

static void test_spatial_sweep_stays_in_rails(void) {
  PanAnimator anim;
  float stored[NB_PLAYERS], pans[NB_PLAYERS];
  fillStored(stored, 0.1f); // tight rails: [0, 0.2]
  float out[NB_PLAYERS];

  anim.update(0, 1.0f, false, stored, out, fixedRand); // seed
  uint32_t now = 0;
  for (int i = 0; i < 200; i++) {
    now += 20; // 20 ms steps, 10 Hz sweep -> 0.2 cycles per tick
    anim.update(now, 1.0f, false, stored, out, fixedRand);
    for (int p = 0; p < NB_PLAYERS; p++) {
      TEST_ASSERT_TRUE(out[p] >= -0.0001f && out[p] <= 0.2001f);
    }
  }
  // And the wave actually moves (not parked at the center).
  bool moved = false;
  for (int p = 0; p < NB_PLAYERS; p++) {
    if (fabsf(out[p] - 0.1f) > 0.001f)
      moved = true;
  }
  TEST_ASSERT_TRUE(moved);
}

static void test_spatial_phase_offset_travels_across_players(void) {
  // With center 0.5 and a slow sweep, neighboring players differ (the
  // per-player PI/4 phase offset) instead of moving in unison.
  PanAnimator anim;
  float stored[NB_PLAYERS], out[NB_PLAYERS];
  fillStored(stored, 0.5f);
  anim.update(0, 0.1f, false, stored, out, fixedRand);
  anim.update(1000, 0.1f, false, stored, out, fixedRand);
  TEST_ASSERT_TRUE(fabsf(out[0] - out[1]) > 0.01f);
}

static void test_random_repicks_on_schedule(void) {
  PanAnimator anim;
  float stored[NB_PLAYERS], out[NB_PLAYERS];
  fillStored(stored, 0.5f);

  // Speed 1.0 -> 150 ms interval; stagger <= 7*(150/8+1) = 133 ms.
  anim.update(1000, 1.0f, true, stored, out, fixedRand); // seed
  for (int p = 0; p < NB_PLAYERS; p++) {
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.5f, out[p]);
  }

  // 1000 ms later every player has re-picked at least once.
  TEST_ASSERT_TRUE(anim.update(2000, 1.0f, true, stored, out, fixedRand));
  for (int p = 0; p < NB_PLAYERS; p++) {
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 100.0f / 255.0f, out[p]);
  }

  // Before the next interval elapses, nothing changes.
  TEST_ASSERT_FALSE(anim.update(2050, 1.0f, true, stored, out, fixedRand));
}

static void test_time_wrap_restarts_cleanly(void) {
  PanAnimator anim;
  float stored[NB_PLAYERS], out[NB_PLAYERS];
  fillStored(stored, 0.25f);

  anim.update(0xFFFFFFF0u, 0.5f, false, stored, out, fixedRand); // seed
  // millis() wrapped: the animator reseeds instead of computing a huge dt.
  TEST_ASSERT_TRUE(anim.update(0x10u, 0.5f, false, stored, out, fixedRand));
  for (int p = 0; p < NB_PLAYERS; p++) {
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.25f, out[p]);
  }
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_swing_bounds_and_center);
  RUN_TEST(test_random_interval_mapping);
  RUN_TEST(test_speed_zero_parks_and_idles);
  RUN_TEST(test_first_tick_seeds_to_stored_pans);
  RUN_TEST(test_spatial_sweep_stays_in_rails);
  RUN_TEST(test_spatial_phase_offset_travels_across_players);
  RUN_TEST(test_random_repicks_on_schedule);
  RUN_TEST(test_time_wrap_restarts_cleanly);
  return UNITY_END();
}