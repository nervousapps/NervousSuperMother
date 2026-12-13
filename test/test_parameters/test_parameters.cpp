// Host tests for the pure parameter module (src/ParametersFormat.cpp).
// The page-map oracle below is the 11 hand-written arrays that used to live
// in ControlMap.h, transcribed verbatim: the generator must reproduce them
// exactly before ControlMap.h is flipped to use it.

#include <unity.h>

#include <math.h>
#include <string.h>

#include "Parameters.h"
#include "param_wiring_stubs.h"

void setUp(void) {}
void tearDown(void) {}

// ---- table integrity ----

static void test_table_order_matches_persisted_target_list(void) {
  const uint8_t expected[PARAM_COUNT] = {0,  1,  2,  4,  5,  6,  7,  8,  9,  10, 11,  12,
                                         13, 16, 17, 18, 19, 20, 21, 22, 23, 24, 147, 148};
  for (uint8_t i = 0; i < PARAM_COUNT; i++) {
    TEST_ASSERT_EQUAL_UINT8(expected[i], kParams[i].id);
    TEST_ASSERT_NOT_NULL(paramDef((ParamId)expected[i]));
  }
}

static bool flagsAre(ParamId id, uint8_t flag) {
  const ParamDef *def = paramDef(id);
  return def && (def->flags & flag);
}

static void test_flag_assignments(void) {
  for (uint8_t i = 0; i < PARAM_COUNT; i++) {
    uint8_t id = kParams[i].id;
    bool mapPlayer = (id >= 1 && id <= 13);
    bool playerPage = (id >= 4 && id <= 13);
    bool boolean = (id == 10 || id == 13 || id == 148);
    bool clipOnly = (id == 6 || (id >= 7 && id <= 12));
    bool persist = (id >= 16 && id <= 24) || id == 148; // all effects/input params persist on write
    TEST_ASSERT_EQUAL_MESSAGE(mapPlayer, flagsAre((ParamId)id, PARAM_MAP_PLAYER), "MAP_PLAYER");
    TEST_ASSERT_EQUAL_MESSAGE(playerPage, flagsAre((ParamId)id, PARAM_PLAYER_PAGE), "PLAYER_PAGE");
    TEST_ASSERT_EQUAL_MESSAGE(boolean, flagsAre((ParamId)id, PARAM_BOOLEAN), "BOOLEAN");
    TEST_ASSERT_EQUAL_MESSAGE(clipOnly, flagsAre((ParamId)id, PARAM_CLIP_ONLY), "CLIP_ONLY");
    TEST_ASSERT_EQUAL_MESSAGE(persist, flagsAre((ParamId)id, PARAM_PERSIST), "PERSIST");
    TEST_ASSERT_EQUAL_MESSAGE(id == 5, flagsAre((ParamId)id, PARAM_CENTER_BAR), "CENTER_BAR");
  }
}

// ---- normalized <-> encoder conversions ----

static void test_encoder_round_trip(void) {
  const float samples[] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f};
  for (uint8_t i = 0; i < PARAM_COUNT; i++) {
    const ParamDef *def = &kParams[i];
    if (def->encoderMax <= def->encoderMin)
      continue;
    float step = 1.0f / (def->encoderMax - def->encoderMin);
    for (float n : samples) {
      long enc = paramEncoderFromNormalized(def->id, n);
      float back = paramNormalizedFromEncoder(def->id, enc);
      TEST_ASSERT_FLOAT_WITHIN_MESSAGE(step + 1e-6f, n, back, def->name);
    }
  }
}

static void test_reverb_time_absolute_ms_domain(void) {
  // encoder domain is absolute milliseconds: 100..5000 for 0.1..5.0 s
  TEST_ASSERT_FLOAT_WITHIN(1e-6f, 0.0f, paramNormalizedFromEncoder(PARAM_REVERB_TIME, 100));
  TEST_ASSERT_FLOAT_WITHIN(1e-6f, 1.0f, paramNormalizedFromEncoder(PARAM_REVERB_TIME, 5000));
  TEST_ASSERT_FLOAT_WITHIN(1e-6f, (1.0f - 0.1f) / 4.9f,
                           paramNormalizedFromEncoder(PARAM_REVERB_TIME, 1000));
  TEST_ASSERT_EQUAL_INT32(1000,
                          paramEncoderFromNormalized(PARAM_REVERB_TIME, (1.0f - 0.1f) / 4.9f));
}

static void test_volume_and_speed_domains(void) {
  TEST_ASSERT_EQUAL_INT32(50, paramEncoderFromNormalized(PARAM_VOLUME, 0.5f));
  TEST_ASSERT_EQUAL_INT32(250, paramEncoderFromNormalized(PARAM_SPEED, 0.5f));
  TEST_ASSERT_FLOAT_WITHIN(1e-6f, 1.0f, paramNormalizedFromEncoder(PARAM_I2S2_VOLUME, 510));
  TEST_ASSERT_FLOAT_WITHIN(1e-6f, 1.0f, paramNormalizedFromEncoder(PARAM_REVERB_LEVEL, 510));
}

// ---- formatting (the ONE formatter per parameter) ----

static void expectFormat(ParamId id, float normalized, const char *expected) {
  char buf[8] = {};
  paramFormat(id, normalized, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING_MESSAGE(expected, buf, paramDef(id)->name);
}

static void test_formats(void) {
  expectFormat(PARAM_VOLUME, 0.5f, "50%");
  expectFormat(PARAM_PAN, 1.0f, "100%");
  expectFormat(PARAM_SPEED, 0.5f, "2.50x");
  expectFormat(PARAM_SPEED, 0.0f, "0.00x");
  expectFormat(PARAM_LOOP_START, 0.42f, "42%");
  expectFormat(PARAM_LOOP_ENABLE, 0.6f, "ON");
  expectFormat(PARAM_LOOP_ENABLE, 0.4f, "OFF");
  expectFormat(PARAM_CV_ENABLE, 1.0f, "ON");
  expectFormat(PARAM_REVERB_TIME, 0.0f, "0.1s");
  expectFormat(PARAM_REVERB_TIME, 1.0f, "5.0s");
  expectFormat(PARAM_REVERB_LEVEL, 0.5f, "100%"); // level 1.0 of 0..2
  expectFormat(PARAM_I2S2_VOLUME, 1.0f, "200%");  // full travel = 2.0 (was dead above 1.0)
  expectFormat(PARAM_USB_VOLUME, 0.5f, "100%");
  expectFormat(PARAM_I2S2_FX_SEND, 1.0f, "100%"); // full travel = 1.0 (was dead above 0.5)
  expectFormat(PARAM_INPUT_GAIN, 0.2f, "1.0");
  expectFormat(PARAM_FX_SEND, 0.25f, "25%");
  // Auto-pan: rate in Hz (0..2.0) and the two modes; the home-screen overlay
  // keeps the first 3 chars, so both stay short.
  expectFormat(PARAM_PAN_SPEED, 0.0f, "0.0Hz");
  expectFormat(PARAM_PAN_SPEED, 0.5f, "5.0Hz");
  expectFormat(PARAM_PAN_SPEED, 1.0f, "10Hz");
  expectFormat(PARAM_PAN_MODE, 0.0f, "SPA");
  expectFormat(PARAM_PAN_MODE, 1.0f, "RND");
  expectFormat(PARAM_PAN_MODE, 0.4f, "SPA");
  expectFormat(PARAM_PAN_MODE, 0.6f, "RND");
}

// ---- page slider maps: generator vs the old hand-written arrays ----

struct OraclePage {
  uint8_t pageId;
  ParamTarget entries[10];
};

static const OraclePage ORACLE[] = {
  // Player parameter pages (ids 4-13 == ParamIds): SLIDE1 = the page's
  // parameter for the player selected with ENC1 (player -1), every other
  // slider disabled (the old 11 hand-written arrays are kept below for the
  // FX pages, which still use SEQUENCE maps).
  {4, {{4, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}}},
  {5, {{5, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}}},
  {8, {{8, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}}},
  {13, {{13, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}}},
  {16,
   {{16, -1}, {17, -1}, {18, -1}, {19, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}}},
  {17,
   {{16, -1}, {17, -1}, {18, -1}, {19, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}}},
  {18,
   {{16, -1}, {17, -1}, {18, -1}, {19, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}}},
  {19,
   {{16, -1}, {17, -1}, {18, -1}, {19, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}}},
  {20, {{20, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}}},
  {21,
   {{21, -1}, {22, -1}, {20, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}}},
  {22,
   {{22, -1}, {21, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}}},
  {23,
   {{23, -1}, {24, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}}},
  {24,
   {{24, -1}, {23, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}}},
  // Auto-pan pages (ids == ParamIds): each carries the other on the next slider
  {147,
   {{147, -1}, {148, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}}},
  {148,
   {{148, -1}, {147, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}}},
};

static void test_page_maps_match_oracle(void) {
  for (const OraclePage &page : ORACLE) {
    ParamTarget out[10];
    TEST_ASSERT_TRUE_MESSAGE(paramPageSliderMap(page.pageId, out), "page has a map");
    for (uint8_t s = 0; s < 10; s++) {
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(page.entries[s].target, out[s].target, "target");
      TEST_ASSERT_EQUAL_INT8_MESSAGE(page.entries[s].player, out[s].player, "player");
    }
  }
}

static void test_pages_without_map_return_false(void) {
  ParamTarget out[10];
  // 4-13 are the player parameter pages (they map, see the oracle above);
  // the rest have no page slider map.
  const uint8_t noMapPages[] = {0, 1, 2, 3, 14, 15, 25, 26, 27, 28, 29, 33, 56, 146};
  for (uint8_t id : noMapPages)
    TEST_ASSERT_FALSE(paramPageSliderMap(id, out));
}

static void test_page_map_targets_exist(void) {
  for (uint8_t i = 0; i < kPageMapCount; i++) {
    ParamTarget out[10];
    TEST_ASSERT_TRUE(paramPageSliderMap(kPageMaps[i].pageId, out));
    for (uint8_t s = 0; s < 10; s++)
      TEST_ASSERT_NOT_NULL(paramDef((ParamId)out[s].target));
  }
}

static void test_per_player_page_resolution(void) {
  // The player parameter pages are the ParamIds 4-13 (no P1..P8 level), and
  // every parameter page follows the player selected with ENC1, so no page is
  // bound to a fixed player.
  TEST_ASSERT_EQUAL(PARAM_VOLUME, paramIdForPage(4));
  TEST_ASSERT_EQUAL(PARAM_CV_ENABLE, paramIdForPage(13));
  TEST_ASSERT_EQUAL(PARAM_REVERB_TIME, paramIdForPage(16));
  TEST_ASSERT_EQUAL_INT(-1, playerForPage(4));
  TEST_ASSERT_EQUAL_INT(-1, playerForPage(13));
  TEST_ASSERT_EQUAL_INT(-1, playerForPage(16));
  TEST_ASSERT_EQUAL_INT(-1, playerForPage(65)); // hidden legacy id, still unbound
  TEST_ASSERT_FALSE(isPlayerParamPage(3));
  TEST_ASSERT_TRUE(isPlayerParamPage(4));
  TEST_ASSERT_TRUE(isPlayerParamPage(13));
  TEST_ASSERT_FALSE(isPlayerParamPage(14));
  TEST_ASSERT_FALSE(isPlayerParamPage(65));
  TEST_ASSERT_FALSE(isPlayerParamPage(144));
  TEST_ASSERT_FALSE(isPlayerParamPage(145));
}

int main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_table_order_matches_persisted_target_list);
  RUN_TEST(test_flag_assignments);
  RUN_TEST(test_encoder_round_trip);
  RUN_TEST(test_reverb_time_absolute_ms_domain);
  RUN_TEST(test_volume_and_speed_domains);
  RUN_TEST(test_formats);
  RUN_TEST(test_page_maps_match_oracle);
  RUN_TEST(test_pages_without_map_return_false);
  RUN_TEST(test_page_map_targets_exist);
  RUN_TEST(test_per_player_page_resolution);
  return UNITY_END();
}
