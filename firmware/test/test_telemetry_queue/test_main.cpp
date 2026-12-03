#include <unity.h>
#include "telemetry_queue.h"

using namespace telemetry;

static Reading makeReading(uint32_t seq) {
  Reading r{};
  r.seq = seq;
  return r;
}

void setUp() { telemetryQueue::clear(); }   // runs before every test
void tearDown() {}

void test_starts_empty() {
  TEST_ASSERT_TRUE(telemetryQueue::isEmpty());
  TEST_ASSERT_EQUAL_UINT16(0, telemetryQueue::size());
}

void test_peek_does_not_remove() {
  telemetryQueue::push(makeReading(1));
  Reading out;
  TEST_ASSERT_TRUE(telemetryQueue::peek(out));
  TEST_ASSERT_EQUAL_UINT32(1, out.seq);
  TEST_ASSERT_EQUAL_UINT16(1, telemetryQueue::size());
}

void test_fifo_order() {
  for (uint32_t i = 1; i <= 3; ++i) telemetryQueue::push(makeReading(i));
  Reading out;
  for (uint32_t i = 1; i <= 3; ++i) {
    TEST_ASSERT_TRUE(telemetryQueue::peek(out));
    TEST_ASSERT_EQUAL_UINT32(i, out.seq);
    telemetryQueue::pop();
  }
  TEST_ASSERT_TRUE(telemetryQueue::isEmpty());
}

void test_empty_operations_fail() {
  Reading out;
  TEST_ASSERT_FALSE(telemetryQueue::peek(out));
  TEST_ASSERT_FALSE(telemetryQueue::pop());
  TEST_ASSERT_EQUAL_UINT16(0, telemetryQueue::size()); // a failed pop must not underflow count
}

void test_overflow_drops_oldest() {
  for (uint32_t i = 1; i <= telemetryQueue::CAPACITY + 1u; ++i) {
    telemetryQueue::push(makeReading(i));
  }
  TEST_ASSERT_TRUE(telemetryQueue::isFull());
  TEST_ASSERT_EQUAL_UINT32(1, telemetryQueue::droppedCount());

  Reading out;
  TEST_ASSERT_TRUE(telemetryQueue::peek(out));
  TEST_ASSERT_EQUAL_UINT32(2, out.seq); // seq 1 was overwritten
}

void test_wraparound() {
  // Move head and tail near the end of the array so the next pushes wrap to index 0
  for (uint32_t i = 0; i < telemetryQueue::CAPACITY - 1u; ++i) {
    telemetryQueue::push(makeReading(0));
    telemetryQueue::pop();
  }

  for (uint32_t i = 1; i <= 5; ++i) telemetryQueue::push(makeReading(i));
  TEST_ASSERT_EQUAL_UINT16(5, telemetryQueue::size());

  Reading out;
  for (uint32_t i = 1; i <= 5; ++i) {
    TEST_ASSERT_TRUE(telemetryQueue::peek(out));
    TEST_ASSERT_EQUAL_UINT32(i, out.seq);
    TEST_ASSERT_TRUE(telemetryQueue::pop());
  }
  TEST_ASSERT_TRUE(telemetryQueue::isEmpty());
}

void test_clear_resets_everything() {
  for (uint32_t i = 0; i < telemetryQueue::CAPACITY + 10u; ++i) {
    telemetryQueue::push(makeReading(i));
  }
  telemetryQueue::clear();
  TEST_ASSERT_TRUE(telemetryQueue::isEmpty());
  TEST_ASSERT_EQUAL_UINT16(0, telemetryQueue::size());
  TEST_ASSERT_EQUAL_UINT32(0, telemetryQueue::droppedCount());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_starts_empty);
  RUN_TEST(test_peek_does_not_remove);
  RUN_TEST(test_fifo_order);
  RUN_TEST(test_empty_operations_fail);
  RUN_TEST(test_overflow_drops_oldest);
  RUN_TEST(test_wraparound);
  RUN_TEST(test_clear_resets_everything);
  return UNITY_END();
}
