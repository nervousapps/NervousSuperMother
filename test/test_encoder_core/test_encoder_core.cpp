// Host tests for the ported encoder core (src/EncoderCore.h): the T41
// EncoderReader semantics — 4 raw counts per detent, %4 emit as abs(raw)/4,
// deadzone wrap, reversed ranges, and the quadrature gray-code decoder.

#include "EncoderCore.h"
#include "param_wiring_stubs.h"
#include "unity.h"

using nsg::EncoderQuantizer;
using nsg::QuadratureCounter;

void setUp() {}
void tearDown() {}

// ---- quadrature decoder ----

void test_quadrature_full_cycle_gives_four_counts() {
  // One detent of the PEC11R = one full gray-code cycle 00->01->11->10->00.
  QuadratureCounter q;
  q.update(1);
  q.update(3);
  q.update(2);
  q.update(0);
  TEST_ASSERT_EQUAL_INT32(4, q.count); // one detent clockwise
}

void test_quadrature_reverse_cycle_gives_negative_counts() {
  QuadratureCounter q;
  q.update(2);
  q.update(3);
  q.update(1);
  q.update(0);
  TEST_ASSERT_EQUAL_INT32(-4, q.count); // one detent counter-clockwise
}

void test_quadrature_illegal_jump_resyncs_without_counting() {
  QuadratureCounter q;
  q.update(3); // two-quadrant jump from 00: no count, state re-syncs
  TEST_ASSERT_EQUAL_INT32(0, q.count);
  TEST_ASSERT_EQUAL_UINT8(3, q.state);
  q.update(0); // back through one valid transition (11->00 is +1... actually illegal)
  // The 11->00 transition is illegal (two quadrants); no count either way.
  TEST_ASSERT_EQUAL_INT32(0, q.count);
}

void test_quadrature_same_level_is_noop() {
  QuadratureCounter q;
  q.update(0);
  q.update(0);
  TEST_ASSERT_EQUAL_INT32(0, q.count);
}

// ---- quantizer: the ported T41 read() logic ----

void test_quantizer_emits_detents_every_four_raw() {
  EncoderQuantizer q;
  q.setMaxValue(10);
  int32_t detents = 0;
  // 1-3 raw: no emit (mid-detent)
  q.accumulate(1);
  TEST_ASSERT_FALSE(q.read(detents));
  q.accumulate(2); // raw = 3
  TEST_ASSERT_FALSE(q.read(detents));
  q.accumulate(1); // raw = 4 -> detent 1
  TEST_ASSERT_TRUE(q.read(detents));
  TEST_ASSERT_EQUAL_INT32(1, detents);
}

void test_quantizer_emits_abs_raw_over_four() {
  EncoderQuantizer q;
  q.setMaxValue(10);
  int32_t detents = 0;
  q.accumulate(8); // raw = 8 -> detent 2
  TEST_ASSERT_TRUE(q.read(detents));
  TEST_ASSERT_EQUAL_INT32(2, detents);
}

void test_quantizer_wraps_forward_past_max_with_deadzone() {
  // The T41 wrap: raw past max+2 (DEADZONE) jumps back to 0; the steps in
  // between (max..max+2) hold the position (emit at max%4==0 stops firing
  // only when the raw value changes to a non-detent — max itself re-emits
  // once).
  EncoderQuantizer q;
  q.setMaxValue(2); // raw range 0..8
  int32_t detents = 0;
  q.accumulate(9); // raw = 9, inside the deadzone band (<= max+2): held
  TEST_ASSERT_FALSE(q.read(detents));
  q.accumulate(2); // raw = 11 > max+2 -> wrap to 0
  TEST_ASSERT_TRUE(q.read(detents));
  TEST_ASSERT_EQUAL_INT32(0, detents);
}

void test_quantizer_wraps_backward_below_zero_with_deadzone() {
  EncoderQuantizer q;
  q.setMaxValue(2);
  int32_t detents = 0;
  q.accumulate(-3); // raw = -3 < -DEADZONE -> wrap to max (raw 8 -> 2)
  TEST_ASSERT_TRUE(q.read(detents));
  TEST_ASSERT_EQUAL_INT32(2, detents);
}

void test_quantizer_set_value_encodes_times_four() {
  EncoderQuantizer q;
  q.setMaxValue(10);
  q.setValue(3);
  TEST_ASSERT_EQUAL_INT32(12, q.value); // raw = detents * 4
  // And the quantizer sees it as a fresh detent (previous starts at -999).
  int32_t detents = 0;
  TEST_ASSERT_TRUE(q.read(detents));
  TEST_ASSERT_EQUAL_INT32(3, detents);
}

void test_quantizer_reversed_range_negates_value_encoding() {
  // The T41: negative max values = reversed direction. setValue stores the
  // negative raw; the emit reports abs(raw)/4 (a position).
  EncoderQuantizer q;
  q.setMaxValue(-10); // caller negates for reversed mode
  q.setValue(4);
  TEST_ASSERT_EQUAL_INT32(-16, q.value);
  int32_t detents = 0;
  TEST_ASSERT_TRUE(q.read(detents));
  TEST_ASSERT_EQUAL_INT32(4, detents); // position, not sign
}

void test_quantizer_reversed_range_wraps() {
  EncoderQuantizer q;
  q.setMaxValue(-2); // raw range 0..-8
  int32_t detents = 0;
  q.accumulate(-11); // raw = -11 < max-2 -> wrap to 0
  TEST_ASSERT_TRUE(q.read(detents));
  TEST_ASSERT_EQUAL_INT32(0, detents);
  q.accumulate(+3); // raw = 3 > +DEADZONE -> wrap to max (raw -8)
  TEST_ASSERT_TRUE(q.read(detents));
  TEST_ASSERT_EQUAL_INT32(2, detents);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_quadrature_full_cycle_gives_four_counts);
  RUN_TEST(test_quadrature_reverse_cycle_gives_negative_counts);
  RUN_TEST(test_quadrature_illegal_jump_resyncs_without_counting);
  RUN_TEST(test_quadrature_same_level_is_noop);
  RUN_TEST(test_quantizer_emits_detents_every_four_raw);
  RUN_TEST(test_quantizer_emits_abs_raw_over_four);
  RUN_TEST(test_quantizer_wraps_forward_past_max_with_deadzone);
  RUN_TEST(test_quantizer_wraps_backward_below_zero_with_deadzone);
  RUN_TEST(test_quantizer_set_value_encodes_times_four);
  RUN_TEST(test_quantizer_reversed_range_negates_value_encoding);
  RUN_TEST(test_quantizer_reversed_range_wraps);
  return UNITY_END();
}
