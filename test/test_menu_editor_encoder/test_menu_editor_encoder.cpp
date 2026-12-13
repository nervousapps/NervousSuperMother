// Regression test for custom menu editors (Control Map, patches, MIDI).
// UiContext routes their input through ENC2, so their hardware range and value
// must be programmed on that same physical encoder.

#include <unity.h>

#include "menu/MenuEditorEncoder.h"
#include "param_wiring_stubs.h"

namespace {
struct FakeDevice {
  int maxIndex = -1;
  int valueIndex = -1;
  long maxValue = -1;
  long value = -1;

  void updateEncodeursMaxValue(int index, long newMaxValue) {
    maxIndex = index;
    maxValue = newMaxValue;
  }

  void updateEncodeursValue(int index, long newValue) {
    valueIndex = index;
    value = newValue;
  }
};

void test_custom_editors_program_enc2(void) {
  FakeDevice device;

  setMenuEditorEncoder(device, 23, 7);
  TEST_ASSERT_EQUAL(1, device.maxIndex);
  TEST_ASSERT_EQUAL(1, device.valueIndex);
  TEST_ASSERT_EQUAL(23, device.maxValue);
  TEST_ASSERT_EQUAL(7, device.value);

  setMenuEditorEncoderValue(device, 9);
  TEST_ASSERT_EQUAL(1, device.valueIndex);
  TEST_ASSERT_EQUAL(9, device.value);
}
} // namespace

void setUp(void) {}
void tearDown(void) {}

int main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_custom_editors_program_enc2);
  return UNITY_END();
}
