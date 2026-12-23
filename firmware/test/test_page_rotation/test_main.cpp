// Unit tests of PageRotation: which data page the OLED shows (lib/aura_ui/). Run on
// the computer: pio test -e native
//
// update() is called every 10 ms, like the application's loop, unless a test says so.

#include <stdint.h>

#include <unity.h>

#include "page_rotation.h"

// Unity looks for these two by their C names.
extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

constexpr RotationInput kNormal = {false, false, false};
constexpr RotationInput kCovered = {true, false, false};
constexpr RotationInput kLearning = {false, true, false};
constexpr RotationInput kSensorError = {false, false, true};

// Calls update() every 10 ms from `from` up to, but not including, `to`. The counter may
// wrap in between. Returns how often it said that the page changed.
int run(PageRotation &rotation, uint32_t from, uint32_t to, const RotationInput &input) {
  int changes = 0;
  for (uint32_t now = from; now != to; now += 10) {
    if (rotation.update(now, input)) changes++;
  }
  return changes;
}

}  // namespace

void test_the_times_are_the_decided_ones() {
  TEST_ASSERT_EQUAL_UINT32(5000, kPageRotateMs);
  TEST_ASSERT_EQUAL_UINT32(15000, kPageHoldMs);
  TEST_ASSERT_EQUAL_UINT8(7, kPageCount);
}

void test_starts_on_the_first_page() {
  PageRotation rotation;
  rotation.begin(1000);
  TEST_ASSERT_EQUAL_UINT8(kPageRoom, rotation.page());
  TEST_ASSERT_FALSE(rotation.stay());
}

void test_the_next_page_comes_after_exactly_5_seconds() {
  PageRotation rotation;
  rotation.begin(1000);
  TEST_ASSERT_FALSE(rotation.update(5999, kNormal));
  TEST_ASSERT_EQUAL_UINT8(kPageRoom, rotation.page());
  TEST_ASSERT_TRUE(rotation.update(6000, kNormal));
  TEST_ASSERT_EQUAL_UINT8(kPagePresence, rotation.page());
  TEST_ASSERT_FALSE(rotation.update(10999, kNormal));
  TEST_ASSERT_TRUE(rotation.update(11000, kNormal));
  TEST_ASSERT_EQUAL_UINT8(kPageRadar, rotation.page());
}

void test_the_rotation_shows_six_pages_and_skips_system() {
  PageRotation rotation;
  rotation.begin(0);
  const uint8_t expected[] = {kPagePresence, kPageRadar,   kPageAc,  kPageLightAir,
                              kPageNetwork,  kPageRoom,    kPagePresence};
  uint32_t now = 0;
  for (const uint8_t page : expected) {
    now += kPageRotateMs;
    TEST_ASSERT_TRUE(rotation.update(now, kNormal));
    TEST_ASSERT_EQUAL_UINT8(page, rotation.page());
  }
}

void test_the_system_page_is_in_the_rotation_while_a_sensor_is_in_error() {
  PageRotation rotation;
  rotation.begin(0);
  TEST_ASSERT_EQUAL_INT(6, run(rotation, 0, 30010, kSensorError));
  TEST_ASSERT_EQUAL_UINT8(kPageSystem, rotation.page());
  // The error goes away: the page still gets its time, then ROOM.
  TEST_ASSERT_EQUAL_INT(0, run(rotation, 30010, 35000, kNormal));
  TEST_ASSERT_TRUE(rotation.update(35000, kNormal));
  TEST_ASSERT_EQUAL_UINT8(kPageRoom, rotation.page());
}

void test_next_shows_the_next_page_at_once_for_15_seconds() {
  PageRotation rotation;
  rotation.begin(0);
  run(rotation, 0, 3000, kNormal);
  rotation.next(3000);
  TEST_ASSERT_EQUAL_UINT8(kPagePresence, rotation.page());
  TEST_ASSERT_EQUAL_INT(0, run(rotation, 3000, 18000, kNormal));
  TEST_ASSERT_TRUE(rotation.update(18000, kNormal));
  TEST_ASSERT_EQUAL_UINT8(kPageRadar, rotation.page());
  // From there on it is 5 seconds again.
  TEST_ASSERT_FALSE(rotation.update(22999, kNormal));
  TEST_ASSERT_TRUE(rotation.update(23000, kNormal));
  TEST_ASSERT_EQUAL_UINT8(kPageAc, rotation.page());
}

void test_a_second_next_starts_the_15_seconds_again() {
  PageRotation rotation;
  rotation.begin(0);
  rotation.next(0);
  run(rotation, 0, 10000, kNormal);
  rotation.next(10000);
  TEST_ASSERT_EQUAL_INT(0, run(rotation, 10000, 25000, kNormal));
  TEST_ASSERT_TRUE(rotation.update(25000, kNormal));
}

void test_next_reaches_every_page_also_system_and_wraps() {
  PageRotation rotation;
  rotation.begin(0);
  for (uint8_t i = 1; i < kPageCount; i++) {
    rotation.next(i);
    TEST_ASSERT_EQUAL_UINT8(i, rotation.page());
  }
  TEST_ASSERT_EQUAL_UINT8(kPageSystem, rotation.page());
  rotation.next(100);
  TEST_ASSERT_EQUAL_UINT8(kPageRoom, rotation.page());
}

void test_system_reached_by_button_stays_15_seconds_and_then_room() {
  PageRotation rotation;
  rotation.begin(0);
  for (int i = 0; i < 6; i++) rotation.next(0);
  TEST_ASSERT_EQUAL_UINT8(kPageSystem, rotation.page());
  TEST_ASSERT_FALSE(rotation.update(14999, kNormal));
  TEST_ASSERT_TRUE(rotation.update(15000, kNormal));
  TEST_ASSERT_EQUAL_UINT8(kPageRoom, rotation.page());
}

void test_stay_stops_the_rotation_and_next_still_works() {
  PageRotation rotation;
  rotation.begin(0);
  rotation.setStay(true);
  TEST_ASSERT_TRUE(rotation.stay());
  TEST_ASSERT_EQUAL_INT(0, run(rotation, 0, 60000, kSensorError));
  rotation.next(60000);
  rotation.next(60000);
  TEST_ASSERT_EQUAL_UINT8(kPageRadar, rotation.page());
  TEST_ASSERT_EQUAL_INT(0, run(rotation, 60000, 120000, kNormal));
  TEST_ASSERT_EQUAL_UINT8(kPageRadar, rotation.page());
}

void test_after_stay_the_page_gets_its_full_5_seconds() {
  PageRotation rotation;
  rotation.begin(0);
  rotation.setStay(true);
  rotation.update(60000, kNormal);
  rotation.setStay(false);
  TEST_ASSERT_FALSE(rotation.update(64999, kNormal));
  TEST_ASSERT_TRUE(rotation.update(65000, kNormal));
}

void test_the_rotation_waits_while_covered_and_then_gives_a_full_5_seconds() {
  PageRotation rotation;
  rotation.begin(0);
  run(rotation, 0, 4000, kNormal);
  TEST_ASSERT_EQUAL_INT(0, run(rotation, 4000, 30010, kCovered));  // the last one at 30000
  TEST_ASSERT_FALSE(rotation.update(34999, kNormal));
  TEST_ASSERT_EQUAL_UINT8(kPageRoom, rotation.page());
  TEST_ASSERT_TRUE(rotation.update(35000, kNormal));
}

void test_next_while_covered_changes_the_page_underneath() {
  PageRotation rotation;
  rotation.begin(0);
  rotation.update(100, kCovered);
  rotation.next(100);
  TEST_ASSERT_EQUAL_UINT8(kPagePresence, rotation.page());
}

void test_learning_shows_the_ac_page_and_does_not_rotate() {
  PageRotation rotation;
  rotation.begin(0);
  TEST_ASSERT_TRUE(rotation.update(1000, kLearning));
  TEST_ASSERT_EQUAL_UINT8(kPageAc, rotation.page());
  TEST_ASSERT_EQUAL_INT(0, run(rotation, 1010, 20000, kLearning));
  TEST_ASSERT_EQUAL_UINT8(kPageAc, rotation.page());
}

void test_after_learning_the_page_from_before_comes_back_for_5_seconds() {
  PageRotation rotation;
  rotation.begin(0);
  rotation.next(0);
  rotation.next(0);
  rotation.update(1000, kLearning);
  TEST_ASSERT_TRUE(rotation.update(2000, kNormal));
  TEST_ASSERT_EQUAL_UINT8(kPageRadar, rotation.page());
  TEST_ASSERT_FALSE(rotation.update(5999, kNormal));
  TEST_ASSERT_TRUE(rotation.update(6000, kNormal));  // 5 s after the last learning update
}

void test_next_does_nothing_while_learning() {
  PageRotation rotation;
  rotation.begin(0);
  rotation.update(1000, kLearning);
  rotation.next(1500);
  TEST_ASSERT_EQUAL_UINT8(kPageAc, rotation.page());
  rotation.update(2000, kNormal);
  TEST_ASSERT_EQUAL_UINT8(kPageRoom, rotation.page());
}

void test_learning_shows_the_ac_page_also_with_stay() {
  PageRotation rotation;
  rotation.begin(0);
  rotation.setStay(true);
  rotation.update(1000, kLearning);
  TEST_ASSERT_EQUAL_UINT8(kPageAc, rotation.page());
  rotation.update(2000, kNormal);
  TEST_ASSERT_EQUAL_UINT8(kPageRoom, rotation.page());
}

void test_learning_on_the_ac_page_is_not_a_page_change() {
  PageRotation rotation;
  rotation.begin(0);
  for (int i = 0; i < 3; i++) rotation.next(0);
  TEST_ASSERT_FALSE(rotation.update(100, kLearning));
  TEST_ASSERT_FALSE(rotation.update(200, kNormal));
}

void test_the_rotation_across_the_millis_wrap() {
  PageRotation rotation;
  const uint32_t start = UINT32_MAX - 1999;  // 2000 ms before the wrap
  rotation.begin(start);
  TEST_ASSERT_FALSE(rotation.update(UINT32_MAX, kNormal));
  TEST_ASSERT_FALSE(rotation.update(0, kNormal));
  TEST_ASSERT_FALSE(rotation.update(2999, kNormal));
  TEST_ASSERT_TRUE(rotation.update(3000, kNormal));
  TEST_ASSERT_EQUAL_UINT8(kPagePresence, rotation.page());
}

void test_the_15_seconds_across_the_millis_wrap() {
  PageRotation rotation;
  const uint32_t start = UINT32_MAX - 9999;  // 10000 ms before the wrap
  rotation.begin(start);
  rotation.next(start);
  TEST_ASSERT_FALSE(rotation.update(4999, kNormal));
  TEST_ASSERT_TRUE(rotation.update(5000, kNormal));
}

void test_a_very_late_update_moves_one_page_only() {
  PageRotation rotation;
  rotation.begin(0);
  TEST_ASSERT_TRUE(rotation.update(60000, kNormal));
  TEST_ASSERT_EQUAL_UINT8(kPagePresence, rotation.page());
  TEST_ASSERT_FALSE(rotation.update(60001, kNormal));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_the_times_are_the_decided_ones);
  RUN_TEST(test_starts_on_the_first_page);
  RUN_TEST(test_the_next_page_comes_after_exactly_5_seconds);
  RUN_TEST(test_the_rotation_shows_six_pages_and_skips_system);
  RUN_TEST(test_the_system_page_is_in_the_rotation_while_a_sensor_is_in_error);
  RUN_TEST(test_next_shows_the_next_page_at_once_for_15_seconds);
  RUN_TEST(test_a_second_next_starts_the_15_seconds_again);
  RUN_TEST(test_next_reaches_every_page_also_system_and_wraps);
  RUN_TEST(test_system_reached_by_button_stays_15_seconds_and_then_room);
  RUN_TEST(test_stay_stops_the_rotation_and_next_still_works);
  RUN_TEST(test_after_stay_the_page_gets_its_full_5_seconds);
  RUN_TEST(test_the_rotation_waits_while_covered_and_then_gives_a_full_5_seconds);
  RUN_TEST(test_next_while_covered_changes_the_page_underneath);
  RUN_TEST(test_learning_shows_the_ac_page_and_does_not_rotate);
  RUN_TEST(test_after_learning_the_page_from_before_comes_back_for_5_seconds);
  RUN_TEST(test_next_does_nothing_while_learning);
  RUN_TEST(test_learning_shows_the_ac_page_also_with_stay);
  RUN_TEST(test_learning_on_the_ac_page_is_not_a_page_change);
  RUN_TEST(test_the_rotation_across_the_millis_wrap);
  RUN_TEST(test_the_15_seconds_across_the_millis_wrap);
  RUN_TEST(test_a_very_late_update_moves_one_page_only);
  return UNITY_END();
}
