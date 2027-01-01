// Host tests for the patch file format (src/ui/PatchStoreCore.h) — the
// Phase 5 T41 cross-compatibility suite. The golden content below is the
// exact byte stream the Teensy firmware writes (src/menu/MenuCallbacks.cpp:
// snprintf("%s|%d|...") + Print::println -> CRLF terminators), so a card
// made on either platform loads on the other (plan §4). The FatFS reader
// loop itself (PatchStore.cpp) is target-only; these tests pin the line
// semantics it relies on: CRLF trimming, String::trim, String::toInt, the
// legacy path-only format and the per-line defaults.

#include <unity.h>
#include <string.h>

#include "PatchStoreCore.h"
// The native env builds src/ParametersFormat.cpp for every test (see
// platformio.ini build_src_filter); its fn pointers need the stubs.
#include "param_wiring_stubs.h"

using namespace nsg::ui;

void setUp(void) {}
void tearDown(void) {}

// ---- helpers ----

// Emulate the FatFS read loop: f_gets fills a buffer up to and including
// the next '\n' (or EOF); parsePatchLine then trims it. Returns the number
// of lines consumed (the readPatchPlayerData loop stops at 8 or EOF).
static int parseFileLines(const char *content, PatchPlayerData out[8]) {
  int lines = 0;
  const char *p = content;
  while (lines < 8 && *p != '\0') {
    const char *nl = strchr(p, '\n');
    char line[256];
    size_t len = nl ? (size_t)(nl - p) + 1 : strlen(p); // include the '\n'
    if (len >= sizeof(line))
      len = sizeof(line) - 1;
    memcpy(line, p, len);
    line[len] = '\0';
    parsePatchLine(line, out[lines]);
    lines++;
    if (!nl)
      break;
    p = nl + 1;
  }
  return lines;
}

// The T41 defaults every parsed field must fall back to.
static void assertPatchDefaults(const PatchPlayerData &d) {
  TEST_ASSERT_EQUAL_INT(50, d.volume);
  TEST_ASSERT_EQUAL_INT(512, d.pan);
  TEST_ASSERT_EQUAL_INT(100, d.speed);
  TEST_ASSERT_EQUAL_INT(0, d.loopStart);
  TEST_ASSERT_EQUAL_INT(100, d.loopEnd);
  TEST_ASSERT_EQUAL_INT(0, d.loopXFade);
  TEST_ASSERT_FALSE(d.loopEnabled);
  TEST_ASSERT_TRUE(d.cvEnabled);
  TEST_ASSERT_EQUAL_INT(0, d.fxSend);
  TEST_ASSERT_EQUAL_INT(0, d.sampleStart);
  TEST_ASSERT_EQUAL_INT(100, d.sampleEnd);
}

// ---- the T41 writer ----

static void test_reset_defaults_match_t41(void) {
  PatchPlayerData d;
  // Poison every field first: the reset must overwrite all of them.
  d.volume = 99;
  d.pan = 999;
  d.speed = 999;
  d.loopStart = 77;
  d.loopEnd = 1;
  d.loopXFade = 77;
  d.loopEnabled = true;
  d.cvEnabled = false;
  d.fxSend = 200;
  d.sampleStart = 42;
  d.sampleEnd = 7;
  strcpy(d.samplePath, "/STALE/PATH.WAV");

  resetPatchPlayerDefaults(d);

  TEST_ASSERT_EQUAL_STRING("", d.samplePath);
  assertPatchDefaults(d);
}

static void test_save_format_is_byte_identical_to_t41(void) {
  // The T41 save body: snprintf("%s|%d|...", path, volume, pan, speed,
  // loopStart, loopEnd, loopXFade, loopEnabled, cvEnabled, fxSend,
  // sampleStart, sampleEnd). Pin the exact rendered bytes.
  PatchLineValues v = {"/SAMPLES/DRUMS/KICK_01.WAV", 73, 640, 112, 5, 95, 15,
                       1,    1,   96,  0,   100};
  char line[256];
  formatPatchLine(line, sizeof(line), v);
  TEST_ASSERT_EQUAL_STRING(
      "/SAMPLES/DRUMS/KICK_01.WAV|73|640|112|5|95|15|1|1|96|0|100", line);
}

static void test_format_parse_round_trip(void) {
  // Every value domain the T41 writer produces survives format -> parse.
  PatchLineValues v = {"/SAMPLES/BANK2/PAD.WAV", 100, 0, 500, 0, 100, 100, 1,
                       0,                       255, 100, 100};
  char line[256];
  formatPatchLine(line, sizeof(line), v);

  PatchPlayerData d;
  parsePatchLine(line, d);

  TEST_ASSERT_EQUAL_STRING(v.samplePath, d.samplePath);
  TEST_ASSERT_EQUAL_INT(v.volume, d.volume);
  TEST_ASSERT_EQUAL_INT(v.pan, d.pan);
  TEST_ASSERT_EQUAL_INT(v.speed, d.speed);
  TEST_ASSERT_EQUAL_INT(v.loopStart, d.loopStart);
  TEST_ASSERT_EQUAL_INT(v.loopEnd, d.loopEnd);
  TEST_ASSERT_EQUAL_INT(v.loopXFade, d.loopXFade);
  TEST_ASSERT_TRUE(d.loopEnabled);
  TEST_ASSERT_FALSE(d.cvEnabled);
  TEST_ASSERT_EQUAL_INT(v.fxSend, d.fxSend);
  TEST_ASSERT_EQUAL_INT(v.sampleStart, d.sampleStart);
  TEST_ASSERT_EQUAL_INT(v.sampleEnd, d.sampleEnd);
}

// ---- golden T41 patch files ----

// A full 8-player patch exactly as the Teensy writes it: CRLF terminators
// (Print::println), 12 pipe-delimited fields per line.
static const char *kGoldenT41Patch =
    "/SAMPLES/DRUMS/KICK_01.WAV|73|640|112|5|95|15|1|1|96|0|100\r\n"
    "/SAMPLES/DRUMS/SNARE_02.WAV|50|512|100|0|100|0|0|1|0|0|100\r\n"
    "/SAMPLES/DRUMS/HAT_CLOSED.WAV|61|300|87|10|80|25|1|0|128|5|70\r\n"
    "/SAMPLES/BASSES/SUB.WAV|88|900|150|20|60|50|1|1|200|10|90\r\n"
    "/SAMPLES/KEYS/EP_01.WAV|50|512|100|0|100|0|0|1|0|0|100\r\n"
    "/SAMPLES/KEYS/STRINGS.WAV|50|512|100|0|100|0|1|1|64|0|100\r\n"
    "/SAMPLES/FX/RISER.WAV|50|512|100|0|100|0|0|1|0|0|100\r\n"
    "/SAMPLES/VOX/CHOP.WAV|50|512|100|0|100|0|0|1|0|0|100\r\n";

static void test_golden_t41_patch_file_parses(void) {
  PatchPlayerData playerData[8]; // fresh: the C++ defaults
  TEST_ASSERT_EQUAL_INT(8, parseFileLines(kGoldenT41Patch, playerData));

  // Player 0 carries non-default values in every field.
  TEST_ASSERT_EQUAL_STRING("/SAMPLES/DRUMS/KICK_01.WAV",
                           playerData[0].samplePath);
  TEST_ASSERT_EQUAL_INT(73, playerData[0].volume);
  TEST_ASSERT_EQUAL_INT(640, playerData[0].pan);
  TEST_ASSERT_EQUAL_INT(112, playerData[0].speed);
  TEST_ASSERT_EQUAL_INT(5, playerData[0].loopStart);
  TEST_ASSERT_EQUAL_INT(95, playerData[0].loopEnd);
  TEST_ASSERT_EQUAL_INT(15, playerData[0].loopXFade);
  TEST_ASSERT_TRUE(playerData[0].loopEnabled);
  TEST_ASSERT_TRUE(playerData[0].cvEnabled);
  TEST_ASSERT_EQUAL_INT(96, playerData[0].fxSend);
  TEST_ASSERT_EQUAL_INT(0, playerData[0].sampleStart);
  TEST_ASSERT_EQUAL_INT(100, playerData[0].sampleEnd);

  // Player 2 exercises the other flag combination.
  TEST_ASSERT_EQUAL_STRING("/SAMPLES/DRUMS/HAT_CLOSED.WAV",
                           playerData[2].samplePath);
  TEST_ASSERT_TRUE(playerData[2].loopEnabled);
  TEST_ASSERT_FALSE(playerData[2].cvEnabled);
  TEST_ASSERT_EQUAL_INT(128, playerData[2].fxSend);

  // Player 3: extreme values (pan 900, speed 150, xfade 50).
  TEST_ASSERT_EQUAL_INT(900, playerData[3].pan);
  TEST_ASSERT_EQUAL_INT(150, playerData[3].speed);
  TEST_ASSERT_EQUAL_INT(50, playerData[3].loopXFade);

  // The remaining lines are the writer's default-state output.
  assertPatchDefaults(playerData[4]);
  TEST_ASSERT_EQUAL_STRING("/SAMPLES/KEYS/EP_01.WAV", playerData[4].samplePath);
}

// The legacy format the T41 parser still accepts: one path per line, no
// pipes — every other field takes the T41 defaults.
static const char *kLegacyT41Patch =
    "/SAMPLES/OLD/A.WAV\r\n"
    "/SAMPLES/OLD/B.WAV\r\n"
    "/SAMPLES/OLD/C.WAV\r\n";

static void test_golden_legacy_patch_file_parses(void) {
  PatchPlayerData playerData[8];
  TEST_ASSERT_EQUAL_INT(3, parseFileLines(kLegacyT41Patch, playerData));

  TEST_ASSERT_EQUAL_STRING("/SAMPLES/OLD/A.WAV", playerData[0].samplePath);
  assertPatchDefaults(playerData[0]);
  TEST_ASSERT_EQUAL_STRING("/SAMPLES/OLD/B.WAV", playerData[1].samplePath);
  assertPatchDefaults(playerData[1]);
  TEST_ASSERT_EQUAL_STRING("/SAMPLES/OLD/C.WAV", playerData[2].samplePath);
  assertPatchDefaults(playerData[2]);

  // Truncated legacy patch: players 3-7 keep their defaults (the T41
  // "Truncated patch" comment).
  assertPatchDefaults(playerData[7]);
  TEST_ASSERT_EQUAL_STRING("", playerData[7].samplePath);
}

// ---- line semantics ----

static void test_line_endings_lf_and_crlf_agree(void) {
  const char *lineCrlf = "/SAMPLES/X.WAV|10|20|30|40|50|60|1|0|70|80|90\r\n";
  const char *lineLf = "/SAMPLES/X.WAV|10|20|30|40|50|60|1|0|70|80|90\n";

  PatchPlayerData a, b;
  char bufA[256], bufB[256];
  strcpy(bufA, lineCrlf);
  strcpy(bufB, lineLf);
  parsePatchLine(bufA, a);
  parsePatchLine(bufB, b);

  TEST_ASSERT_EQUAL_STRING("/SAMPLES/X.WAV", a.samplePath);
  TEST_ASSERT_EQUAL_INT(10, a.volume);
  TEST_ASSERT_EQUAL_INT(90, a.sampleEnd);
  TEST_ASSERT_EQUAL_MEMORY(&a, &b, sizeof(a));
}

static void test_legacy_line_whitespace_is_trimmed(void) {
  // The T41 applied String::trim (both ends) to every line before the
  // format check — a hand-edited legacy card with stray spaces still loads
  // with a clean path.
  PatchPlayerData d;
  char line[256];
  strcpy(line, "   /SAMPLES/EDITED.WAV   \r\n");
  parsePatchLine(line, d);
  TEST_ASSERT_EQUAL_STRING("/SAMPLES/EDITED.WAV", d.samplePath);
}

static void test_missing_fields_fall_back_to_defaults(void) {
  // A new-format line truncated mid-way (hand-edited card): the fields it
  // carries parse, the rest take the T41 defaults — never the buffer's
  // prior content.
  PatchPlayerData d;
  d.volume = 99; // poison
  d.cvEnabled = false;
  char line[256];
  strcpy(line, "/SAMPLES/PARTIAL.WAV|60|700|85\r\n");
  parsePatchLine(line, d);

  TEST_ASSERT_EQUAL_STRING("/SAMPLES/PARTIAL.WAV", d.samplePath);
  TEST_ASSERT_EQUAL_INT(60, d.volume);
  TEST_ASSERT_EQUAL_INT(700, d.pan);
  TEST_ASSERT_EQUAL_INT(85, d.speed);
  TEST_ASSERT_EQUAL_INT(0, d.loopStart);   // defaulted
  TEST_ASSERT_EQUAL_INT(100, d.loopEnd);   // defaulted
  TEST_ASSERT_TRUE(d.cvEnabled);           // defaulted (poison overwritten)
  TEST_ASSERT_EQUAL_INT(100, d.sampleEnd); // defaulted
}

static void test_extra_fields_are_ignored(void) {
  // More than 12 fields (a newer writer?): fields 0-11 parse, the rest are
  // skipped — the T41 switch had no case past 11.
  PatchPlayerData d;
  char line[256];
  strcpy(line, "/S/A.WAV|1|2|3|4|5|6|1|1|9|10|11|12|13|EXTRA\r\n");
  parsePatchLine(line, d);
  TEST_ASSERT_EQUAL_STRING("/S/A.WAV", d.samplePath);
  TEST_ASSERT_EQUAL_INT(11, d.sampleEnd); // field 11, not 12
}

static void test_empty_and_bare_pipe_lines(void) {
  // An empty line (trailing blank in the file): legacy format with an empty
  // path — the same result the T41 per-line parse produced.
  PatchPlayerData d;
  char line[256];
  strcpy(line, "\r\n");
  parsePatchLine(line, d);
  TEST_ASSERT_EQUAL_STRING("", d.samplePath);
  assertPatchDefaults(d);

  // A bare pipe: field 0 empty, field 1 present.
  strcpy(line, "|\r\n");
  parsePatchLine(line, d);
  TEST_ASSERT_EQUAL_STRING("", d.samplePath);
  TEST_ASSERT_EQUAL_INT(0, d.volume);
  TEST_ASSERT_EQUAL_INT(512, d.pan); // rest still defaulted
}

static void test_path_truncated_at_99_chars(void) {
  // samplePath is 100 bytes; snprintf truncates like the T41
  // fieldStr.toCharArray(samplePath, 100) did.
  char longPath[160];
  memset(longPath, 'A', sizeof(longPath) - 1);
  longPath[sizeof(longPath) - 1] = '\0';

  PatchLineValues v = {longPath, 50, 512, 100, 0, 100, 0, 0, 1, 0, 0, 100};
  char line[512];
  formatPatchLine(line, sizeof(line), v);

  PatchPlayerData d;
  char lineBuf[512];
  strcpy(lineBuf, line);
  parsePatchLine(lineBuf, d);

  TEST_ASSERT_EQUAL_UINT(99, strlen(d.samplePath));
  for (int i = 0; i < 99; i++)
    TEST_ASSERT_EQUAL_CHAR('A', d.samplePath[i]);
}

// ---- field integer semantics (String::toInt) ----

static void test_field_int_semantics(void) {
  TEST_ASSERT_EQUAL_INT(42, patchFieldInt("42", 2));
  TEST_ASSERT_EQUAL_INT(42, patchFieldInt(" 42", 3));
  TEST_ASSERT_EQUAL_INT(42, patchFieldInt("  42 ", 6)); // trailing space: the
                                                        // caller trims fields,
                                                        // but toInt tolerated
  TEST_ASSERT_EQUAL_INT(-7, patchFieldInt("-7", 2));
  TEST_ASSERT_EQUAL_INT(3, patchFieldInt("+3", 2));
  TEST_ASSERT_EQUAL_INT(0, patchFieldInt("", 0));
  TEST_ASSERT_EQUAL_INT(0, patchFieldInt("abc", 3));
  TEST_ASSERT_EQUAL_INT(0, patchFieldInt("   ", 3));
  TEST_ASSERT_EQUAL_INT(12, patchFieldInt("12abc", 5)); // stops at 'a'
  TEST_ASSERT_EQUAL_INT(-15, patchFieldInt(" -15xyz", 8));
}

static void test_patch_trim_line(void) {
  char s[64];

  strcpy(s, "  /SAMPLES/A.WAV \r\n");
  TEST_ASSERT_EQUAL_UINT(14, patchTrimLine(s));
  TEST_ASSERT_EQUAL_STRING("/SAMPLES/A.WAV", s);

  strcpy(s, "abc");
  TEST_ASSERT_EQUAL_UINT(3, patchTrimLine(s));
  TEST_ASSERT_EQUAL_STRING("abc", s);

  strcpy(s, "   \t \r\n");
  TEST_ASSERT_EQUAL_UINT(0, patchTrimLine(s));
  TEST_ASSERT_EQUAL_STRING("", s);
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_reset_defaults_match_t41);
  RUN_TEST(test_save_format_is_byte_identical_to_t41);
  RUN_TEST(test_format_parse_round_trip);
  RUN_TEST(test_golden_t41_patch_file_parses);
  RUN_TEST(test_golden_legacy_patch_file_parses);
  RUN_TEST(test_line_endings_lf_and_crlf_agree);
  RUN_TEST(test_legacy_line_whitespace_is_trimmed);
  RUN_TEST(test_missing_fields_fall_back_to_defaults);
  RUN_TEST(test_extra_fields_are_ignored);
  RUN_TEST(test_empty_and_bare_pipe_lines);
  RUN_TEST(test_path_truncated_at_99_chars);
  RUN_TEST(test_field_int_semantics);
  RUN_TEST(test_patch_trim_line);
  return UNITY_END();
}