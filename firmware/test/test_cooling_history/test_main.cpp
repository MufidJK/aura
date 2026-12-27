// Unit tests of the last 3 AC sessions and their stored bytes
// (lib/aura_cooling/cooling_history). Run on the computer: pio test -e native

#include <stddef.h>
#include <stdint.h>

#include <unity.h>

#include "cooling_history.h"

extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

CoolingSession sessionOf(int16_t first) {
  CoolingSession session = {};
  for (size_t i = 0; i < kCoolingPoints; i++) {
    session.tenthsC[i] = static_cast<int16_t>(first - static_cast<int16_t>(i));
  }
  return session;
}

CoolingHistory historyOf(int count) {
  CoolingHistory history;
  for (int i = 0; i < count; i++) addCoolingSession(history, sessionOf(static_cast<int16_t>(300 + i)));
  return history;
}

}  // namespace

void test_the_oldest_session_goes_when_a_fourth_one_comes() {
  const CoolingHistory history = historyOf(4);
  TEST_ASSERT_EQUAL_INT(3, history.count);
  TEST_ASSERT_EQUAL_INT(301, history.sessions[0].tenthsC[0]);
  TEST_ASSERT_EQUAL_INT(302, history.sessions[1].tenthsC[0]);
  TEST_ASSERT_EQUAL_INT(303, history.sessions[2].tenthsC[0]);
  TEST_ASSERT_EQUAL_INT(285, history.sessions[2].tenthsC[18]);
}

void test_the_size_never_grows() {
  uint8_t bytes[kCoolingBytesMax] = {};
  TEST_ASSERT_EQUAL_UINT32(2, encodeCoolingHistory(historyOf(0), bytes));
  TEST_ASSERT_EQUAL_UINT32(40, encodeCoolingHistory(historyOf(1), bytes));
  TEST_ASSERT_EQUAL_UINT32(116, encodeCoolingHistory(historyOf(3), bytes));
  TEST_ASSERT_EQUAL_UINT32(116, encodeCoolingHistory(historyOf(50), bytes));
}

// These bytes outlive a firmware update, so an accidental change of the format must fail.
void test_the_exact_bytes() {
  CoolingHistory history = historyOf(1);
  history.sessions[0].tenthsC[1] = -5;
  history.sessions[0].tenthsC[2] = kNoTemperature;
  uint8_t bytes[kCoolingBytesMax] = {};
  encodeCoolingHistory(history, bytes);
  const uint8_t expected[] = {1, 1, 0x2C, 0x01, 0xFB, 0xFF, 0x00, 0x80};
  for (size_t i = 0; i < sizeof(expected); i++) TEST_ASSERT_EQUAL_INT(expected[i], bytes[i]);
}

void test_bytes_and_back() {
  for (int count = 0; count <= 3; count++) {
    CoolingHistory history = historyOf(count);
    if (count > 0) history.sessions[0].tenthsC[4] = kNoTemperature;
    if (count > 1) history.sessions[1].tenthsC[0] = -99;
    uint8_t bytes[kCoolingBytesMax] = {};
    const size_t length = encodeCoolingHistory(history, bytes);

    CoolingHistory back = historyOf(2);
    TEST_ASSERT_TRUE(decodeCoolingHistory(bytes, length, back));
    TEST_ASSERT_EQUAL_INT(count, back.count);
    for (int s = 0; s < count; s++) {
      for (size_t i = 0; i < kCoolingPoints; i++) {
        TEST_ASSERT_EQUAL_INT(history.sessions[s].tenthsC[i], back.sessions[s].tenthsC[i]);
      }
    }
  }
}

void test_other_bytes_are_refused_and_give_an_empty_history() {
  uint8_t bytes[kCoolingBytesMax] = {};
  const size_t length = encodeCoolingHistory(historyOf(2), bytes);
  CoolingHistory back = historyOf(1);
  TEST_ASSERT_FALSE(decodeCoolingHistory(bytes, length - 1, back));
  TEST_ASSERT_EQUAL_INT(0, back.count);
  TEST_ASSERT_FALSE(decodeCoolingHistory(bytes, length + 1, back));
  TEST_ASSERT_FALSE(decodeCoolingHistory(bytes, 1, back));
  TEST_ASSERT_FALSE(decodeCoolingHistory(bytes, 0, back));
  TEST_ASSERT_FALSE(decodeCoolingHistory(nullptr, length, back));

  bytes[0] = 2;  // another format
  TEST_ASSERT_FALSE(decodeCoolingHistory(bytes, length, back));
  bytes[0] = 1;
  bytes[1] = 4;  // more sessions than there can be
  TEST_ASSERT_FALSE(decodeCoolingHistory(bytes, length, back));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_the_oldest_session_goes_when_a_fourth_one_comes);
  RUN_TEST(test_the_size_never_grows);
  RUN_TEST(test_the_exact_bytes);
  RUN_TEST(test_bytes_and_back);
  RUN_TEST(test_other_bytes_are_refused_and_give_an_empty_history);
  return UNITY_END();
}
