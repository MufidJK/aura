// Unit tests of TempHumidityTracker (lib/aura_temperature/). Run on the computer:
// pio test -e native
//
// All times are unsigned milliseconds, as millis() gives them.

#include <math.h>
#include <stdint.h>

#include <unity.h>

#include "temp_humidity_tracker.h"

// Unity looks for these two by their C names.
extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

TempHumidityReading good(float temperatureC, float humidityPct) {
  return {true, temperatureC, humidityPct, nullptr};
}

TempHumidityReading failed() { return failedReading("read failed"); }

}  // namespace

void test_new_tracker_has_no_value_and_no_error() {
  TempHumidityTracker tracker;
  TEST_ASSERT_FALSE(tracker.hasValidReading());
  TEST_ASSERT_FALSE(tracker.hasUsableValue());
  TEST_ASSERT_FALSE(tracker.sensorError());
  TEST_ASSERT_FALSE(tracker.lastValidReading().ok);
  TEST_ASSERT_EQUAL_UINT32(0, tracker.lastValidAgeMs());
  TEST_ASSERT_EQUAL_UINT32(0, tracker.consecutiveFailures());
}

void test_valid_reading_is_accepted() {
  TempHumidityTracker tracker;
  const TempHumidityReading result = tracker.update(good(24.5f, 60.0f), 1000);
  TEST_ASSERT_TRUE(result.ok);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 24.5f, result.temperatureC);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 60.0f, result.humidityPct);
  TEST_ASSERT_TRUE(tracker.hasValidReading());
  TEST_ASSERT_TRUE(tracker.hasUsableValue());
  TEST_ASSERT_FALSE(tracker.sensorError());
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 24.5f, tracker.lastValidReading().temperatureC);
  TEST_ASSERT_EQUAL_UINT32(0, tracker.consecutiveFailures());
}

void test_readings_at_the_plausible_limits_are_accepted() {
  TempHumidityTracker cold;
  TEST_ASSERT_TRUE(cold.update(good(-10.0f, 0.0f), 0).ok);
  TempHumidityTracker hot;
  TEST_ASSERT_TRUE(hot.update(good(60.0f, 100.0f), 0).ok);
}

void test_temperature_above_range_counts_as_failed() {
  TempHumidityTracker tracker;
  const TempHumidityReading result = tracker.update(good(60.1f, 50.0f), 0);
  TEST_ASSERT_FALSE(result.ok);
  TEST_ASSERT_EQUAL_STRING("out of range", result.error);
  TEST_ASSERT_FALSE(tracker.hasValidReading());
  TEST_ASSERT_EQUAL_UINT32(1, tracker.consecutiveFailures());
}

void test_temperature_below_range_counts_as_failed() {
  TempHumidityTracker tracker;
  TEST_ASSERT_FALSE(tracker.update(good(-10.1f, 50.0f), 0).ok);
  TEST_ASSERT_EQUAL_UINT32(1, tracker.consecutiveFailures());
}

void test_humidity_above_range_counts_as_failed() {
  TempHumidityTracker tracker;
  TEST_ASSERT_FALSE(tracker.update(good(25.0f, 100.1f), 0).ok);
  TEST_ASSERT_EQUAL_UINT32(1, tracker.consecutiveFailures());
}

void test_humidity_below_range_counts_as_failed() {
  TempHumidityTracker tracker;
  TEST_ASSERT_FALSE(tracker.update(good(25.0f, -0.1f), 0).ok);
  TEST_ASSERT_EQUAL_UINT32(1, tracker.consecutiveFailures());
}

void test_not_a_number_counts_as_failed() {
  TempHumidityTracker tracker;
  const TempHumidityReading result = tracker.update(good(NAN, 50.0f), 0);
  TEST_ASSERT_FALSE(result.ok);
  TEST_ASSERT_EQUAL_STRING("NaN", result.error);
}

void test_sensor_error_text_is_passed_on() {
  TempHumidityTracker tracker;
  const TempHumidityReading result = tracker.update(failedReading("checksum"), 0);
  TEST_ASSERT_FALSE(result.ok);
  TEST_ASSERT_EQUAL_STRING("checksum", result.error);
}

void test_failed_reading_without_error_text_gets_a_default() {
  TempHumidityTracker tracker;
  const TempHumidityReading result = tracker.update({false, NAN, NAN, nullptr}, 0);
  TEST_ASSERT_FALSE(result.ok);
  TEST_ASSERT_EQUAL_STRING("read failed", result.error);
}

void test_failed_reading_keeps_the_last_valid_one() {
  TempHumidityTracker tracker;
  tracker.update(good(24.5f, 60.0f), 1000);
  tracker.update(failed(), 3000);
  TEST_ASSERT_TRUE(tracker.hasValidReading());
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 24.5f, tracker.lastValidReading().temperatureC);
}

void test_no_error_after_two_failed_reads_in_a_row() {
  TempHumidityTracker tracker;
  tracker.update(good(24.5f, 60.0f), 1000);
  tracker.update(failed(), 3000);
  tracker.update(failed(), 5000);
  TEST_ASSERT_EQUAL_UINT32(2, tracker.consecutiveFailures());
  TEST_ASSERT_FALSE(tracker.sensorError());
  TEST_ASSERT_TRUE(tracker.hasUsableValue());
}

void test_error_after_three_failed_reads_in_a_row() {
  TempHumidityTracker tracker;
  tracker.update(good(24.5f, 60.0f), 1000);
  tracker.update(failed(), 3000);
  tracker.update(failed(), 5000);
  tracker.update(failed(), 7000);
  TEST_ASSERT_EQUAL_UINT32(3, tracker.consecutiveFailures());
  TEST_ASSERT_TRUE(tracker.sensorError());
  // The old value is still there, but must not be used for AC decisions.
  TEST_ASSERT_TRUE(tracker.hasValidReading());
  TEST_ASSERT_FALSE(tracker.hasUsableValue());
}

void test_three_out_of_range_readings_in_a_row_are_an_error() {
  TempHumidityTracker tracker;
  tracker.update(good(99.0f, 50.0f), 0);
  tracker.update(good(99.0f, 50.0f), 2000);
  tracker.update(good(99.0f, 50.0f), 4000);
  TEST_ASSERT_TRUE(tracker.sensorError());
}

void test_one_good_read_clears_the_failure_count() {
  TempHumidityTracker tracker;
  tracker.update(failed(), 0);
  tracker.update(failed(), 2000);
  tracker.update(good(24.5f, 60.0f), 4000);
  TEST_ASSERT_EQUAL_UINT32(0, tracker.consecutiveFailures());
  // Two more failures are again below the limit of three.
  tracker.update(failed(), 6000);
  tracker.update(failed(), 8000);
  TEST_ASSERT_FALSE(tracker.sensorError());
}

void test_value_is_usable_exactly_60_seconds_after_the_reading() {
  TempHumidityTracker tracker;
  tracker.update(good(24.5f, 60.0f), 1000);
  tracker.tick(1000 + 60000);
  TEST_ASSERT_TRUE(tracker.hasUsableValue());
  TEST_ASSERT_EQUAL_UINT32(60000, tracker.lastValidAgeMs());
}

void test_value_older_than_60_seconds_is_not_usable_after_tick() {
  TempHumidityTracker tracker;
  tracker.update(good(24.5f, 60.0f), 1000);
  tracker.tick(1000 + 60001);
  TEST_ASSERT_TRUE(tracker.sensorError());
  TEST_ASSERT_FALSE(tracker.hasUsableValue());
  TEST_ASSERT_TRUE(tracker.hasValidReading());
}

void test_expired_value_stays_expired_until_the_next_valid_reading() {
  TempHumidityTracker tracker;
  tracker.update(good(24.5f, 60.0f), 1000);
  tracker.tick(70000);
  TEST_ASSERT_FALSE(tracker.hasUsableValue());
  tracker.update(good(25.0f, 61.0f), 71000);
  TEST_ASSERT_TRUE(tracker.hasUsableValue());
  TEST_ASSERT_FALSE(tracker.sensorError());
}

void test_failed_reading_after_a_long_gap_expires_the_old_value() {
  TempHumidityTracker tracker;
  tracker.update(good(24.5f, 60.0f), 1000);
  tracker.update(failed(), 70000);
  TEST_ASSERT_TRUE(tracker.sensorError());
  TEST_ASSERT_EQUAL_UINT32(1, tracker.consecutiveFailures());
}

void test_age_is_measured_from_the_last_valid_reading() {
  TempHumidityTracker tracker;
  tracker.update(good(24.5f, 60.0f), 1000);
  tracker.tick(1500);
  TEST_ASSERT_EQUAL_UINT32(500, tracker.lastValidAgeMs());
}

void test_age_is_correct_when_millis_wraps_around() {
  const uint32_t before = 4294966296u;  // 1000 ms before the wrap
  TempHumidityTracker tracker;
  tracker.update(good(24.5f, 60.0f), before);
  tracker.tick(1000);  // 1000 ms after the wrap: 2000 ms later
  TEST_ASSERT_EQUAL_UINT32(2000, tracker.lastValidAgeMs());
  TEST_ASSERT_TRUE(tracker.hasUsableValue());
}

void test_value_expires_across_the_millis_wrap() {
  const uint32_t before = 4294966296u;
  TempHumidityTracker tracker;
  tracker.update(good(24.5f, 60.0f), before);
  tracker.tick(59000);  // 60000 ms later
  TEST_ASSERT_TRUE(tracker.hasUsableValue());
  tracker.tick(59001);  // 60001 ms later
  TEST_ASSERT_FALSE(tracker.hasUsableValue());
}

void test_expired_value_does_not_look_new_when_the_counter_comes_round() {
  TempHumidityTracker tracker;
  tracker.update(good(24.5f, 60.0f), 1000);
  tracker.tick(70000);  // expired
  // 49 days later the counter is close to the old reading time again: the age
  // looks like 5 ms, but the value must stay expired.
  tracker.tick(1005);
  TEST_ASSERT_TRUE(tracker.sensorError());
  TEST_ASSERT_FALSE(tracker.hasUsableValue());
}

void test_change_between_the_last_two_valid_readings_is_kept() {
  TempHumidityTracker tracker;
  tracker.update(good(24.0f, 50.0f), 0);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, tracker.lastTemperatureChangeC());
  tracker.update(good(25.5f, 48.0f), 2000);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.5f, tracker.lastTemperatureChangeC());
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 2.0f, tracker.lastHumidityChangePct());
}

void test_failed_reading_does_not_change_the_recorded_change() {
  TempHumidityTracker tracker;
  tracker.update(good(24.0f, 50.0f), 0);
  tracker.update(good(25.5f, 48.0f), 2000);
  tracker.update(failed(), 4000);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.5f, tracker.lastTemperatureChangeC());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_new_tracker_has_no_value_and_no_error);
  RUN_TEST(test_valid_reading_is_accepted);
  RUN_TEST(test_readings_at_the_plausible_limits_are_accepted);
  RUN_TEST(test_temperature_above_range_counts_as_failed);
  RUN_TEST(test_temperature_below_range_counts_as_failed);
  RUN_TEST(test_humidity_above_range_counts_as_failed);
  RUN_TEST(test_humidity_below_range_counts_as_failed);
  RUN_TEST(test_not_a_number_counts_as_failed);
  RUN_TEST(test_sensor_error_text_is_passed_on);
  RUN_TEST(test_failed_reading_without_error_text_gets_a_default);
  RUN_TEST(test_failed_reading_keeps_the_last_valid_one);
  RUN_TEST(test_no_error_after_two_failed_reads_in_a_row);
  RUN_TEST(test_error_after_three_failed_reads_in_a_row);
  RUN_TEST(test_three_out_of_range_readings_in_a_row_are_an_error);
  RUN_TEST(test_one_good_read_clears_the_failure_count);
  RUN_TEST(test_value_is_usable_exactly_60_seconds_after_the_reading);
  RUN_TEST(test_value_older_than_60_seconds_is_not_usable_after_tick);
  RUN_TEST(test_expired_value_stays_expired_until_the_next_valid_reading);
  RUN_TEST(test_failed_reading_after_a_long_gap_expires_the_old_value);
  RUN_TEST(test_age_is_measured_from_the_last_valid_reading);
  RUN_TEST(test_age_is_correct_when_millis_wraps_around);
  RUN_TEST(test_value_expires_across_the_millis_wrap);
  RUN_TEST(test_expired_value_does_not_look_new_when_the_counter_comes_round);
  RUN_TEST(test_change_between_the_last_two_valid_readings_is_kept);
  RUN_TEST(test_failed_reading_does_not_change_the_recorded_change);
  return UNITY_END();
}
