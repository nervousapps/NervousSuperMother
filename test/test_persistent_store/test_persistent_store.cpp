// Host tests for the persistent-store framing (src/PersistentStore.h).
// The QSPI backend (PersistentStoreQspi.h) is target-only; everything here
// exercises the pure slot/CRC logic that makes saves power-cut safe.

#include <unity.h>
#include <string.h>

#include "PersistentStore.h"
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
  return UNITY_END();
}