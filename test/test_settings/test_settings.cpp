// Host tests for the AppSettings struct, its migration chain and the typed
// accessors (src/Settings.h). The QSPI persistence backend (Settings.cpp)
// is target-only; everything here exercises the pure logic that decides
// what an older blob becomes on the new hardware.

#include <unity.h>
#include <string.h>

#include "Settings.h"
// The native env builds src/ParametersFormat.cpp for every test (see
// platformio.ini build_src_filter); its fn pointers need the stubs.
#include "param_wiring_stubs.h"

void setUp(void) {}
void tearDown(void) {}

// ---- defaults ----

static void test_defaults_are_current_version(void) {
  AppSettings s;
  TEST_ASSERT_EQUAL_HEX16(SETTINGS_MAGIC, s.magic);
  TEST_ASSERT_EQUAL_UINT8(7, s.version);
  for (int i = 0; i < CV_COUNT; i++) {
    TEST_ASSERT_EQUAL_UINT8(CV_ROLE_CV, s.cvMode[i]);
    TEST_ASSERT_EQUAL_UINT16(CV_THRESHOLD_DEFAULT_MV, s.cvThresholdMv[i]);
  }
  TEST_ASSERT_EQUAL_INT8(50, s.playerVolume[0]);
  TEST_ASSERT_EQUAL_UINT16(512, s.playerPan[0]);
  TEST_ASSERT_EQUAL_UINT8(0, s.panSpeed);
  TEST_ASSERT_FALSE(s.panMode);
  TEST_ASSERT_EQUAL_UINT8(16, s.midiChannel);
}

// ---- migration chain ----

static void test_v1_migrates_to_v7(void) {
  AppSettings s; // start from defaults, then emulate a v1 blob
  s.version = 1;
  // v1 stored volumes on a 0-10 scale ...
  for (int i = 0; i < 8; i++) {
    s.playerVolume[i] = (int8_t)(i + 1); // 1..8
  }
  // ... and two legacy pan values instead of per-player pans.
  s.reservedPanLegacy[0] = 300;
  s.reservedPanLegacy[1] = 700;

  TEST_ASSERT_TRUE(settingsMigrate(s));

  TEST_ASSERT_EQUAL_UINT8(7, s.version);
  // volumes rescaled x10
  TEST_ASSERT_EQUAL_INT8(10, s.playerVolume[0]);
  TEST_ASSERT_EQUAL_INT8(80, s.playerVolume[7]);
  // legacy pans fanned out to the players
  for (int i = 0; i < 4; i++) {
    TEST_ASSERT_EQUAL_UINT16(300, s.playerPan[i]);
    TEST_ASSERT_EQUAL_UINT16(700, s.playerPan[i + 4]);
  }
  // v6 fields defaulted
  TEST_ASSERT_EQUAL_UINT16(409, s.nmmMasterVolume);
  TEST_ASSERT_EQUAL_UINT8(0, s.panSpeed);
  TEST_ASSERT_FALSE(s.panMode);
  // v7 fields defaulted
  for (int i = 0; i < CV_COUNT; i++) {
    TEST_ASSERT_EQUAL_UINT8(CV_ROLE_CV, s.cvMode[i]);
    TEST_ASSERT_EQUAL_UINT16(CV_THRESHOLD_DEFAULT_MV, s.cvThresholdMv[i]);
  }
}

static void test_v2_migrates_volumes_but_keeps_pans(void) {
  AppSettings s;
  s.version = 2;
  s.playerVolume[0] = 5;
  s.playerPan[0] = 123;

  TEST_ASSERT_TRUE(settingsMigrate(s));
  TEST_ASSERT_EQUAL_UINT8(7, s.version);
  TEST_ASSERT_EQUAL_INT8(50, s.playerVolume[0]); // 5 * 10
  TEST_ASSERT_EQUAL_UINT16(123, s.playerPan[0]); // untouched
}

static void test_v4_migrates_to_v7(void) {
  AppSettings s;
  s.version = 4;
  s.nmmMasterVolume = 0; // v4 lacked it (garbage in the blob)
  s.midiChannel = 0;

  TEST_ASSERT_TRUE(settingsMigrate(s));
  TEST_ASSERT_EQUAL_UINT8(7, s.version);
  TEST_ASSERT_EQUAL_UINT16(409, s.nmmMasterVolume);
  TEST_ASSERT_EQUAL_UINT8(16, s.midiChannel);
  TEST_ASSERT_EQUAL_UINT8(0, s.panSpeed);
}

static void test_v5_migrates_to_v7(void) {
  AppSettings s;
  s.version = 5;

  TEST_ASSERT_TRUE(settingsMigrate(s));
  TEST_ASSERT_EQUAL_UINT8(7, s.version);
  TEST_ASSERT_EQUAL_UINT8(0, s.panSpeed);
  TEST_ASSERT_FALSE(s.panMode);
}

static void test_v6_gains_cv_fields_only(void) {
  AppSettings s;
  s.version = 6;
  s.playerVolume[0] = 33; // must survive untouched

  TEST_ASSERT_TRUE(settingsMigrate(s));
  TEST_ASSERT_EQUAL_UINT8(7, s.version);
  TEST_ASSERT_EQUAL_INT8(33, s.playerVolume[0]);
  for (int i = 0; i < CV_COUNT; i++) {
    TEST_ASSERT_EQUAL_UINT8(CV_ROLE_CV, s.cvMode[i]);
    TEST_ASSERT_EQUAL_UINT16(CV_THRESHOLD_DEFAULT_MV, s.cvThresholdMv[i]);
  }
}

static void test_v7_is_a_noop(void) {
  AppSettings s;
  TEST_ASSERT_FALSE(settingsMigrate(s)); // already current
  TEST_ASSERT_EQUAL_UINT8(7, s.version);
}

static void test_unknown_version_resets_to_defaults(void) {
  AppSettings s;
  s.version = 3; // never existed
  s.playerVolume[0] = 99;
  s.cvMode[0] = CV_ROLE_TRIGGER;

  TEST_ASSERT_TRUE(settingsMigrate(s));
  AppSettings def;
  TEST_ASSERT_EQUAL_UINT8(def.version, s.version);
  TEST_ASSERT_EQUAL_INT8(50, s.playerVolume[0]);
  TEST_ASSERT_EQUAL_UINT8(CV_ROLE_CV, s.cvMode[0]);
}

static void test_migration_is_idempotent(void) {
  AppSettings s;
  s.version = 1;
  TEST_ASSERT_TRUE(settingsMigrate(s));
  TEST_ASSERT_FALSE(settingsMigrate(s)); // second pass changes nothing
  TEST_ASSERT_EQUAL_UINT8(7, s.version);
}

// ---- typed accessors ----

static void test_pan_accessor_round_trip(void) {
  Settings st;
  st.setPlayerPan(2, 0.25f);
  TEST_ASSERT_FLOAT_WITHIN(0.002f, 0.25f, st.getPlayerPan(2));
  st.setPlayerPan(2, 2.0f); // clamped
  TEST_ASSERT_EQUAL_UINT16(1023, st.getData().playerPan[2]);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.5f, st.getPlayerPan(99)); // out of range
}

static void test_cv_mode_accessors(void) {
  Settings st;
  TEST_ASSERT_EQUAL_UINT8(CV_ROLE_CV, st.getCvMode(0));
  st.setCvMode(1, CV_ROLE_TRIGGER);
  TEST_ASSERT_EQUAL_UINT8(CV_ROLE_TRIGGER, st.getCvMode(1));
  st.setCvMode(9, CV_ROLE_TRIGGER); // out of range: ignored
  TEST_ASSERT_EQUAL_UINT8(CV_ROLE_CV, st.getCvMode(9));
}

static void test_cv_threshold_accessor_clamps(void) {
  Settings st;
  TEST_ASSERT_EQUAL_UINT16(CV_THRESHOLD_DEFAULT_MV, st.getCvThresholdMv(3));
  st.setCvThresholdMv(3, 1500);
  TEST_ASSERT_EQUAL_UINT16(1500, st.getCvThresholdMv(3));
  st.setCvThresholdMv(3, 9999); // clamped to 5000 mV
  TEST_ASSERT_EQUAL_UINT16(5000, st.getCvThresholdMv(3));
}

static void test_master_volume_round_trip(void) {
  Settings st;
  st.setMasterVolume(0.8f);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.8f, st.getMasterVolume());
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_defaults_are_current_version);
  RUN_TEST(test_v1_migrates_to_v7);
  RUN_TEST(test_v2_migrates_volumes_but_keeps_pans);
  RUN_TEST(test_v4_migrates_to_v7);
  RUN_TEST(test_v5_migrates_to_v7);
  RUN_TEST(test_v6_gains_cv_fields_only);
  RUN_TEST(test_v7_is_a_noop);
  RUN_TEST(test_unknown_version_resets_to_defaults);
  RUN_TEST(test_migration_is_idempotent);
  RUN_TEST(test_pan_accessor_round_trip);
  RUN_TEST(test_cv_mode_accessors);
  RUN_TEST(test_cv_threshold_accessor_clamps);
  RUN_TEST(test_master_volume_round_trip);
  return UNITY_END();
}