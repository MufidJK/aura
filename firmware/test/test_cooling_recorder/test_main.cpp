// Unit tests of the AC session recorder (lib/aura_cooling/cooling_recorder). Run on the
// computer: pio test -e native

#include <stddef.h>
#include <stdint.h>

#include <unity.h>

#include "cooling_recorder.h"

extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

constexpr uint32_t kSecond = 1000;
constexpr uint32_t kMinute = 60 * kSecond;

// Plays time in steps of 10 seconds. The temperature is 300 (30.0 degrees) minus 1 for each
// full minute since `coolingFrom`, so a stored value shows when it was taken.
struct Room {
  CoolingRecorder recorder = {};
  CoolingSession finished = {};
  uint32_t now = 0;
  uint32_t coolingFrom = 0;
  bool tempOk = true;
  int sessions = 0;

  void play(AcPowerState power, uint32_t minutes) {
    const uint32_t steps = minutes * 6;
    for (uint32_t i = 0; i < steps; i++) {
      const int16_t tenths = static_cast<int16_t>(300 - static_cast<int>((now - coolingFrom) / kMinute));
      if (recorder.update(now, power, tempOk, tenths, finished)) sessions++;
      now += 10 * kSecond;
    }
  }
  void off(uint32_t minutes) { play(AcPowerState::Off, minutes); }
  void on(uint32_t minutes) { play(AcPowerState::On, minutes); }
  void unknown(uint32_t minutes) { play(AcPowerState::Unknown, minutes); }
  // The usual start: long enough off, and the first moment with the AC on is minute 0.
  void turnOn() {
    off(30);
    coolingFrom = now;
  }
};

void assertPoints(const CoolingSession &session, size_t known) {
  for (size_t i = 0; i < kCoolingPoints; i++) {
    const int expected = i < known ? 300 - 5 * static_cast<int>(i) : kNoTemperature;
    TEST_ASSERT_EQUAL_INT(expected, session.tenthsC[i]);
  }
}

}  // namespace

void test_a_long_session_ends_after_90_minutes_with_a_temperature_every_5_minutes() {
  Room room;
  room.turnOn();
  room.on(90);
  TEST_ASSERT_EQUAL_INT(0, room.sessions);
  TEST_ASSERT_TRUE(room.recorder.running());
  room.on(1);
  TEST_ASSERT_EQUAL_INT(1, room.sessions);
  TEST_ASSERT_FALSE(room.recorder.running());
  assertPoints(room.finished, 19);
}

void test_an_ac_that_stays_on_gives_one_session() {
  Room room;
  room.turnOn();
  room.on(300);
  TEST_ASSERT_EQUAL_INT(1, room.sessions);
}

void test_the_time_since_the_ac_turned_on() {
  Room room;
  TEST_ASSERT_EQUAL_UINT32(0, room.recorder.runningMs(room.now));
  room.turnOn();
  room.on(12);
  TEST_ASSERT_EQUAL_UINT32(12 * kMinute, room.recorder.runningMs(room.now));
}

void test_less_than_30_minutes_off_before_is_not_a_session() {
  Room room;
  room.off(29);
  room.on(100);
  TEST_ASSERT_EQUAL_INT(0, room.sessions);
}

void test_an_unknown_state_before_is_not_off() {
  Room room;
  room.unknown(60);
  room.on(100);
  TEST_ASSERT_EQUAL_INT(0, room.sessions);

  Room interrupted;
  interrupted.off(20);
  interrupted.unknown(1);
  interrupted.off(20);
  interrupted.on(100);
  TEST_ASSERT_EQUAL_INT(0, interrupted.sessions);
}

void test_a_session_that_ends_early_keeps_only_the_time_the_ac_was_on() {
  Room room;
  room.turnOn();
  room.on(41);
  room.off(15);
  TEST_ASSERT_EQUAL_INT(0, room.sessions);
  room.off(1);
  TEST_ASSERT_EQUAL_INT(1, room.sessions);
  assertPoints(room.finished, 9);  // 0 to 40 minutes
}

void test_a_session_shorter_than_30_minutes_is_not_kept() {
  Room room;
  room.turnOn();
  room.on(29);
  room.off(20);
  TEST_ASSERT_EQUAL_INT(0, room.sessions);
  TEST_ASSERT_FALSE(room.recorder.running());

  Room enough;
  enough.turnOn();
  enough.on(31);
  enough.off(20);
  TEST_ASSERT_EQUAL_INT(1, enough.sessions);
  assertPoints(enough.finished, 7);
}

void test_a_pause_of_15_minutes_is_part_of_the_session() {
  Room room;
  room.turnOn();
  room.on(20);
  room.off(15);
  room.on(56);
  TEST_ASSERT_EQUAL_INT(1, room.sessions);
  assertPoints(room.finished, 19);
}

void test_90_minutes_that_end_in_a_pause_leave_the_pause_out() {
  Room room;
  room.turnOn();
  room.on(81);
  room.off(10);
  TEST_ASSERT_EQUAL_INT(1, room.sessions);
  assertPoints(room.finished, 17);  // 0 to 80 minutes
}

void test_an_unknown_state_ends_the_session_there() {
  Room room;
  room.turnOn();
  room.on(41);
  room.unknown(1);
  TEST_ASSERT_EQUAL_INT(1, room.sessions);
  assertPoints(room.finished, 9);

  Room inPause;
  inPause.turnOn();
  inPause.on(36);
  inPause.off(10);
  inPause.unknown(1);
  TEST_ASSERT_EQUAL_INT(1, inPause.sessions);
  assertPoints(inPause.finished, 8);  // 0 to 35 minutes
}

void test_two_missing_temperatures_stay_missing_and_the_session_goes_on() {
  Room room;
  room.turnOn();
  room.on(12);
  room.tempOk = false;
  room.on(10);  // 15 and 20 minutes
  room.tempOk = true;
  room.on(70);
  TEST_ASSERT_EQUAL_INT(1, room.sessions);
  TEST_ASSERT_EQUAL_INT(290, room.finished.tenthsC[2]);
  TEST_ASSERT_EQUAL_INT(kNoTemperature, room.finished.tenthsC[3]);
  TEST_ASSERT_EQUAL_INT(kNoTemperature, room.finished.tenthsC[4]);
  TEST_ASSERT_EQUAL_INT(275, room.finished.tenthsC[5]);
  TEST_ASSERT_EQUAL_INT(210, room.finished.tenthsC[18]);
}

void test_three_missing_temperatures_end_the_session_before_them() {
  Room room;
  room.turnOn();
  room.on(42);
  room.tempOk = false;
  room.on(15);  // 45, 50 and 55 minutes
  room.tempOk = true;
  room.on(40);
  TEST_ASSERT_EQUAL_INT(1, room.sessions);
  assertPoints(room.finished, 9);

  Room early;
  early.turnOn();
  early.on(12);
  early.tempOk = false;
  early.on(15);
  early.tempOk = true;
  early.on(70);
  TEST_ASSERT_EQUAL_INT(0, early.sessions);
}

void test_no_temperature_at_the_start_is_not_a_session() {
  Room room;
  room.tempOk = false;
  room.turnOn();
  room.on(1);
  room.tempOk = true;
  room.on(95);
  TEST_ASSERT_EQUAL_INT(0, room.sessions);
}

void test_moments_that_were_skipped_stay_missing() {
  Room room;
  room.turnOn();
  room.on(12);
  room.now += 10 * kMinute;  // nobody called for 10 minutes
  room.on(70);
  TEST_ASSERT_EQUAL_INT(1, room.sessions);
  TEST_ASSERT_EQUAL_INT(kNoTemperature, room.finished.tenthsC[3]);
  TEST_ASSERT_EQUAL_INT(278, room.finished.tenthsC[4]);  // taken at 22 minutes, the first call
  TEST_ASSERT_EQUAL_INT(275, room.finished.tenthsC[5]);
}

void test_the_next_session_needs_30_minutes_off_again() {
  Room room;
  room.turnOn();
  room.on(91);
  room.off(20);
  room.on(91);
  TEST_ASSERT_EQUAL_INT(1, room.sessions);
  room.turnOn();
  room.on(91);
  TEST_ASSERT_EQUAL_INT(2, room.sessions);
  assertPoints(room.finished, 19);
}

void test_a_session_across_the_millis_wrap() {
  Room room;
  room.now = UINT32_MAX - 50 * kMinute + 1;
  room.turnOn();
  room.on(91);
  TEST_ASSERT_EQUAL_INT(1, room.sessions);
  assertPoints(room.finished, 19);
}

void test_an_ac_that_is_off_for_longer_than_the_millis_wrap_can_start_a_session() {
  Room room;
  room.off(31);
  room.now += UINT32_MAX - 29 * kMinute + 1;  // the time since "off" is only 2 minutes again
  room.off(1);
  room.coolingFrom = room.now;
  room.on(91);
  TEST_ASSERT_EQUAL_INT(1, room.sessions);
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_a_long_session_ends_after_90_minutes_with_a_temperature_every_5_minutes);
  RUN_TEST(test_an_ac_that_stays_on_gives_one_session);
  RUN_TEST(test_the_time_since_the_ac_turned_on);
  RUN_TEST(test_less_than_30_minutes_off_before_is_not_a_session);
  RUN_TEST(test_an_unknown_state_before_is_not_off);
  RUN_TEST(test_a_session_that_ends_early_keeps_only_the_time_the_ac_was_on);
  RUN_TEST(test_a_session_shorter_than_30_minutes_is_not_kept);
  RUN_TEST(test_a_pause_of_15_minutes_is_part_of_the_session);
  RUN_TEST(test_90_minutes_that_end_in_a_pause_leave_the_pause_out);
  RUN_TEST(test_an_unknown_state_ends_the_session_there);
  RUN_TEST(test_two_missing_temperatures_stay_missing_and_the_session_goes_on);
  RUN_TEST(test_three_missing_temperatures_end_the_session_before_them);
  RUN_TEST(test_no_temperature_at_the_start_is_not_a_session);
  RUN_TEST(test_moments_that_were_skipped_stay_missing);
  RUN_TEST(test_the_next_session_needs_30_minutes_off_again);
  RUN_TEST(test_a_session_across_the_millis_wrap);
  RUN_TEST(test_an_ac_that_is_off_for_longer_than_the_millis_wrap_can_start_a_session);
  return UNITY_END();
}
