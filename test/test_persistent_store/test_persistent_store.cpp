// Host tests for the persistent-store framing (src/PersistentStore.h).
// The QSPI backend (PersistentStoreQspi.h) is target-only; everything here
// exercises the pure slot/CRC logic that makes saves power-cut safe —
// including the REAL payloads (AppSettings, ControlMap) and the
// migration-then-persist round-trip the loaders run (Phase 5).

#include <unity.h>
#include <string.h>

#include "ControlMap.h"
#include "PersistentStore.h"
#include "Settings.h"
// The native env builds src/ParametersFormat.cpp for every test (see
// platformio.ini build_src_filter); its fn pointers need the stubs.
#include "param_wiring_stubs.h"

using namespace nsg;

void setUp(void) {}
void tearDown(void) {}

struct Blob {
  uint32_t magic;
  uint32_t value;
  uint16_t seq;
};

static void fill_erased(uint8_t* slot, uint32_t size) {
  memset(slot, 0xFF, size);
}

// ---- CRC32 ----

static void test_crc32_known_vector(void) {
  // Standard CRC-32 (ISO-HDLC) check value for "123456789".
  const char* s = "123456789";
  TEST_ASSERT_EQUAL_HEX32(0xCBF43926u, PersistentStoreCrc32(s, 9));
  TEST_ASSERT_EQUAL_HEX32(0x00000000u, PersistentStoreCrc32(s, 0));
}

static void test_crc32_changes_with_single_bit(void) {
  uint8_t a[4] = {0x00, 0x00, 0x00, 0x00};
  uint8_t b[4] = {0x00, 0x00, 0x00, 0x01};
  TEST_ASSERT_NOT_EQUAL(PersistentStoreCrc32(a, 4),
                        PersistentStoreCrc32(b, 4));
}

// ---- slot round-trip ----

static void test_write_then_validate_slot(void) {
  uint8_t slot[kPersistentStoreSlotSize];
  fill_erased(slot, sizeof(slot));

  Blob blob = {0xDEADBEEFu, 0x1234u, 7};
  PersistentStoreWriteSlot(slot, kPersistentStoreSlotSize, 7, &blob,
                           sizeof(blob));

  TEST_ASSERT_TRUE(PersistentStoreSlotValid(slot, kPersistentStoreSlotSize,
                                            sizeof(blob)));

  // Payload survives at the documented offset.
  Blob out;
  memcpy(&out, slot + PersistentStorePayloadOffset(), sizeof(out));
  TEST_ASSERT_EQUAL_UINT32(blob.magic, out.magic);
  TEST_ASSERT_EQUAL_UINT32(blob.value, out.value);
  TEST_ASSERT_EQUAL_UINT16(blob.seq, out.seq);
}

static void test_erased_slot_is_invalid(void) {
  uint8_t slot[kPersistentStoreSlotSize];
  fill_erased(slot, sizeof(slot));
  TEST_ASSERT_FALSE(PersistentStoreSlotValid(slot, kPersistentStoreSlotSize,
                                             sizeof(Blob)));
}

// ---- rejection paths ----

static void test_corrupt_payload_rejected(void) {
  uint8_t slot[kPersistentStoreSlotSize];
  fill_erased(slot, sizeof(slot));
  Blob blob = {1, 2, 3};
  PersistentStoreWriteSlot(slot, kPersistentStoreSlotSize, 1, &blob,
                           sizeof(blob));

  slot[PersistentStorePayloadOffset()] ^= 0x01; // flip a payload bit
  TEST_ASSERT_FALSE(PersistentStoreSlotValid(slot, kPersistentStoreSlotSize,
                                             sizeof(blob)));
}

static void test_wrong_magic_rejected(void) {
  uint8_t slot[kPersistentStoreSlotSize];
  fill_erased(slot, sizeof(slot));
  Blob blob = {1, 2, 3};
  PersistentStoreWriteSlot(slot, kPersistentStoreSlotSize, 1, &blob,
                           sizeof(blob));

  reinterpret_cast<PersistentStoreSlotHeader*>(slot)->magic ^= 1u;
  TEST_ASSERT_FALSE(PersistentStoreSlotValid(slot, kPersistentStoreSlotSize,
                                             sizeof(blob)));
}

static void test_wrong_format_version_rejected(void) {
  uint8_t slot[kPersistentStoreSlotSize];
  fill_erased(slot, sizeof(slot));
  Blob blob = {1, 2, 3};
  PersistentStoreWriteSlot(slot, kPersistentStoreSlotSize, 1, &blob,
                           sizeof(blob));

  reinterpret_cast<PersistentStoreSlotHeader*>(slot)->version += 1;
  TEST_ASSERT_FALSE(PersistentStoreSlotValid(slot, kPersistentStoreSlotSize,
                                             sizeof(blob)));
}

static void test_size_mismatch_rejected(void) {
  uint8_t slot[kPersistentStoreSlotSize];
  fill_erased(slot, sizeof(slot));
  Blob blob = {1, 2, 3};
  PersistentStoreWriteSlot(slot, kPersistentStoreSlotSize, 1, &blob,
                           sizeof(blob));

  // Caller expects a different payload size than the slot holds.
  TEST_ASSERT_FALSE(PersistentStoreSlotValid(slot, kPersistentStoreSlotSize,
                                             sizeof(blob) + 1));
}

static void test_partial_write_rejected(void) {
  // Header committed but payload truncated: the size field lies beyond the
  // slot end — must not validate.
  uint8_t slot[kPersistentStoreSlotSize];
  fill_erased(slot, sizeof(slot));
  Blob    blob = {1, 2, 3};
  PersistentStoreWriteSlot(slot, kPersistentStoreSlotSize, 1, &blob,
                           sizeof(blob));

  PersistentStoreSlotHeader* h
      = reinterpret_cast<PersistentStoreSlotHeader*>(slot);
  h->size = kPersistentStoreSlotSize; // absurd size
  TEST_ASSERT_FALSE(PersistentStoreSlotValid(slot, kPersistentStoreSlotSize,
                                             sizeof(blob)));
}

// ---- sequence ordering ----

static void test_seq_ordering_with_wraparound(void) {
  TEST_ASSERT_TRUE(PersistentStoreSeqAfter(1, 0));
  TEST_ASSERT_TRUE(PersistentStoreSeqAfter(0, 0xFFFF)); // wrapped forward
  TEST_ASSERT_FALSE(PersistentStoreSeqAfter(0, 1));
  TEST_ASSERT_FALSE(PersistentStoreSeqAfter(0xFFFF, 0));
  TEST_ASSERT_TRUE(PersistentStoreSeqAfter(0x8000, 0x0001));
  TEST_ASSERT_FALSE(PersistentStoreSeqAfter(0x0001, 0x8000));
}

// ---- the REAL payloads (Phase 5: settings/control-map round-trip) ----

// The persisted structs must fit the 4 KiB slot (header + payload). The
// QSPI backend memcpy's the struct verbatim, so this is the layout contract.
static_assert(sizeof(AppSettings) <= kPersistentStoreSlotSize -
                                      PersistentStorePayloadOffset(),
              "AppSettings does not fit a persistent-store slot");
static_assert(sizeof(ControlMap) <= kPersistentStoreSlotSize -
                                       PersistentStorePayloadOffset(),
              "ControlMap does not fit a persistent-store slot");

static void test_appsettings_struct_round_trip(void) {
  AppSettings in; // defaults
  in.playerVolume[3] = 77;
  in.playerPan[5] = 900;
  in.fxReverbTime = 3333;
  in.nmmMasterVolume = 512;
  in.midiChannel = 7;
  in.panSpeed = 42;
  in.panMode = true;
  in.cvMode[2] = CV_ROLE_TRIGGER;
  in.cvThresholdMv[2] = 1800;

  uint8_t slot[kPersistentStoreSlotSize];
  fill_erased(slot, sizeof(slot));
  PersistentStoreWriteSlot(slot, sizeof(slot), 1, &in, sizeof(in));

  TEST_ASSERT_TRUE(PersistentStoreSlotValid(slot, sizeof(slot), sizeof(in)));

  AppSettings out;
  memcpy(&out, slot + PersistentStorePayloadOffset(), sizeof(out));
  TEST_ASSERT_EQUAL_MEMORY(&in, &out, sizeof(in));
}

static void test_controlmap_struct_round_trip(void) {
  ControlMap in;
  defaultsControlMap(in);
  in.controls[4].target = PARAM_VOLUME; // user remap
  in.controls[4].player = 2;
  in.controls[12].target = TARGET_NONE;

  uint8_t slot[kPersistentStoreSlotSize];
  fill_erased(slot, sizeof(slot));
  PersistentStoreWriteSlot(slot, sizeof(slot), 2, &in, sizeof(in));

  TEST_ASSERT_TRUE(PersistentStoreSlotValid(slot, sizeof(slot), sizeof(in)));

  ControlMap out;
  memcpy(&out, slot + PersistentStorePayloadOffset(), sizeof(out));
  TEST_ASSERT_EQUAL_MEMORY(&in, &out, sizeof(in));
  TEST_ASSERT_EQUAL_HEX16(CONTROL_MAP_MAGIC, out.magic);
  TEST_ASSERT_EQUAL_UINT8(CONTROL_MAP_VERSION, out.version);
}

// The load path the target code runs: an old blob migrates, then persists.
// Emulates Settings.cpp's load (magic check is the caller's job) with a v1
// blob, and proves the migrated v7 struct survives the framing intact.
static void test_migration_then_persist_round_trip(void) {
  AppSettings blob; // start from defaults, then emulate a v1 blob
  blob.version = 1;
  for (int i = 0; i < 8; i++) {
    blob.playerVolume[i] = (int8_t)(i + 1); // 0-10 scale
  }
  blob.reservedPanLegacy[0] = 300;
  blob.reservedPanLegacy[1] = 700;

  TEST_ASSERT_TRUE(settingsMigrate(blob)); // v1 -> v7
  TEST_ASSERT_EQUAL_UINT8(7, blob.version);

  uint8_t slot[kPersistentStoreSlotSize];
  fill_erased(slot, sizeof(slot));
  PersistentStoreWriteSlot(slot, sizeof(slot), 3, &blob, sizeof(blob));
  TEST_ASSERT_TRUE(PersistentStoreSlotValid(slot, sizeof(slot),
                                            sizeof(blob)));

  AppSettings out;
  memcpy(&out, slot + PersistentStorePayloadOffset(), sizeof(out));
  TEST_ASSERT_EQUAL_MEMORY(&blob, &out, sizeof(out));
  // The migrated values survived the round-trip.
  TEST_ASSERT_EQUAL_UINT8(7, out.version);
  TEST_ASSERT_EQUAL_INT8(10, out.playerVolume[0]); // 1 * 10
  TEST_ASSERT_EQUAL_UINT16(300, out.playerPan[0]);
  TEST_ASSERT_EQUAL_UINT16(700, out.playerPan[7]);
  TEST_ASSERT_EQUAL_UINT16(409, out.nmmMasterVolume);
  for (int i = 0; i < CV_COUNT; i++) {
    TEST_ASSERT_EQUAL_UINT8(CV_ROLE_CV, out.cvMode[i]);
    TEST_ASSERT_EQUAL_UINT16(CV_THRESHOLD_DEFAULT_MV, out.cvThresholdMv[i]);
  }
}

static void test_corrupt_real_struct_rejected(void) {
  // A single flipped bit anywhere in the real payload must be caught by the
  // CRC — the power-cut/corruption contract on the actual structs.
  AppSettings in;
  uint8_t slot[kPersistentStoreSlotSize];
  fill_erased(slot, sizeof(slot));
  PersistentStoreWriteSlot(slot, sizeof(slot), 1, &in, sizeof(in));
  TEST_ASSERT_TRUE(PersistentStoreSlotValid(slot, sizeof(slot), sizeof(in)));

  slot[PersistentStorePayloadOffset() + sizeof(in) / 2] ^= 0x01;
  TEST_ASSERT_FALSE(PersistentStoreSlotValid(slot, sizeof(slot),
                                             sizeof(in)));
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(test_crc32_known_vector);
  RUN_TEST(test_crc32_changes_with_single_bit);
  RUN_TEST(test_write_then_validate_slot);
  RUN_TEST(test_erased_slot_is_invalid);
  RUN_TEST(test_corrupt_payload_rejected);
  RUN_TEST(test_wrong_magic_rejected);
  RUN_TEST(test_wrong_format_version_rejected);
  RUN_TEST(test_size_mismatch_rejected);
  RUN_TEST(test_partial_write_rejected);
  RUN_TEST(test_seq_ordering_with_wraparound);
  RUN_TEST(test_appsettings_struct_round_trip);
  RUN_TEST(test_controlmap_struct_round_trip);
  RUN_TEST(test_migration_then_persist_round_trip);
  RUN_TEST(test_corrupt_real_struct_rejected);
  return UNITY_END();
}