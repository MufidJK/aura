// Unit tests of the fixed-width text for the screen and the serial log
// (lib/aura_ui/status_text.cpp). Run on the computer: pio test -e native
//
// Temperatures are in tenths of a degree, light in tenths of a lux, distances in
// centimetres. Short values are padded with spaces on the left, so that a
// screen line does not jump when a sensor fails.

#include <stdint.h>
#include <string.h>

#include <unity.h>

#include "status_text.h"

// Unity looks for these two by their C names.
extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

// Each helper formats into a buffer of kStatusTextSize, as the application does.
#define CHECK_TEMPERATURE(expected, valid, tenths)                       \
  do {                                                                   \
    char out[kStatusTextSize];                                           \
    formatTemperature(out, sizeof(out), (valid), (tenths));              \
    TEST_ASSERT_EQUAL_STRING((expected), out);                           \
  } while (0)

#define CHECK_HUMIDITY(expected, valid, percent)                         \
  do {                                                                   \
    char out[kStatusTextSize];                                           \
    formatHumidity(out, sizeof(out), (valid), (percent));                \
    TEST_ASSERT_EQUAL_STRING((expected), out);                           \
  } while (0)

#define CHECK_LUX(expected, valid, tenths)                               \
  do {                                                                   \
    char out[kStatusTextSize];                                           \
    formatLux(out, sizeof(out), (valid), (tenths));                      \
    TEST_ASSERT_EQUAL_STRING((expected), out);                           \
  } while (0)

#define CHECK_PROBE(expected, valid, tenths)                             \
  do {                                                                   \
    char out[kStatusTextSize];                                           \
    formatProbe(out, sizeof(out), (valid), (tenths));                    \
    TEST_ASSERT_EQUAL_STRING((expected), out);                           \
  } while (0)

#define CHECK_TIME(expected, valid, hour, minute)                        \
  do {                                                                   \
    char out[kStatusTextSize];                                           \
    formatTime(out, sizeof(out), (valid), (hour), (minute));             \
    TEST_ASSERT_EQUAL_STRING((expected), out);                           \
  } while (0)

#define CHECK_UPTIME(expected, seconds)                                  \
  do {                                                                   \
    char out[kStatusTextSize];                                           \
    formatUptime(out, sizeof(out), (seconds));                           \
    TEST_ASSERT_EQUAL_STRING((expected), out);                           \
  } while (0)

// stale, state, moving cm, still cm, detection cm
#define CHECK_RADAR(expected, stale, state, movingCm, stillCm, detectionCm)           \
  do {                                                                                \
    char out[kStatusTextSize];                                                        \
    formatRadar(out, sizeof(out), (stale), (state), (movingCm), (stillCm),            \
                (detectionCm));                                                       \
    TEST_ASSERT_EQUAL_STRING((expected), out);                                        \
  } while (0)

}  // namespace

// --- Temperature -------------------------------------------------------------

void test_temperature_27_4() { CHECK_TEMPERATURE("27.4C", true, 274); }
void test_temperature_minus_2_5() { CHECK_TEMPERATURE("-2.5C", true, -25); }
void test_temperature_half_a_degree_is_padded() { CHECK_TEMPERATURE(" 0.5C", true, 5); }
void test_temperature_minus_half_a_degree() { CHECK_TEMPERATURE("-0.5C", true, -5); }
void test_temperature_zero() { CHECK_TEMPERATURE(" 0.0C", true, 0); }
void test_temperature_highest_shown_value() { CHECK_TEMPERATURE("99.9C", true, 999); }
void test_temperature_lowest_shown_value() { CHECK_TEMPERATURE("-9.9C", true, -99); }
void test_temperature_100_0_is_not_shown() { CHECK_TEMPERATURE("--.-C", true, 1000); }
void test_temperature_minus_10_0_is_not_shown() { CHECK_TEMPERATURE("--.-C", true, -100); }
void test_invalid_temperature_is_dashes() { CHECK_TEMPERATURE("--.-C", false, 274); }

// --- Humidity ----------------------------------------------------------------

void test_humidity_65_is_padded() { CHECK_HUMIDITY(" 65%", true, 65); }
void test_humidity_100() { CHECK_HUMIDITY("100%", true, 100); }
void test_humidity_0_is_padded_twice() { CHECK_HUMIDITY("  0%", true, 0); }
void test_humidity_101_is_not_shown() { CHECK_HUMIDITY(" --%", true, 101); }
void test_humidity_below_0_is_not_shown() { CHECK_HUMIDITY(" --%", true, -1); }
void test_invalid_humidity_is_dashes() { CHECK_HUMIDITY(" --%", false, 65); }

// --- Light -------------------------------------------------------------------

void test_lux_3_4_has_one_decimal() { CHECK_LUX("  3.4 lx", true, 34); }
void test_lux_9_9_has_one_decimal() { CHECK_LUX("  9.9 lx", true, 99); }
void test_lux_0_0() { CHECK_LUX("  0.0 lx", true, 0); }
void test_lux_10_is_a_whole_number() { CHECK_LUX("   10 lx", true, 100); }
void test_lux_123_is_a_whole_number() { CHECK_LUX("  123 lx", true, 1230); }
void test_lux_rounds_down_to_a_whole_number() { CHECK_LUX("   10 lx", true, 109); }
void test_lux_99999_is_the_highest_value() { CHECK_LUX("99999 lx", true, 999990); }
void test_lux_above_99999_is_clamped() { CHECK_LUX("99999 lx", true, 1000000); }
void test_lux_far_above_99999_is_clamped() { CHECK_LUX("99999 lx", true, INT32_MAX); }
void test_invalid_lux_is_dashes() { CHECK_LUX("   -- lx", false, 123); }
void test_negative_lux_is_dashes() { CHECK_LUX("   -- lx", true, -1); }

// --- Probe -------------------------------------------------------------------

void test_probe_12_3() { CHECK_PROBE("12.3C", true, 123); }
void test_probe_minus_half_a_degree() { CHECK_PROBE("-0.5C", true, -5); }
void test_invalid_probe_is_two_dashes_with_the_same_width() { CHECK_PROBE("   --", false, 123); }
void test_probe_out_of_the_shown_range_is_two_dashes() { CHECK_PROBE("   --", true, 1000); }

// --- Radar -------------------------------------------------------------------

void test_radar_moving_target() { CHECK_RADAR("moving 1.2m", false, 1, 120, 0, 0); }
void test_radar_still_target_rounds_85_cm_up_to_0_9_m() {
  CHECK_RADAR("still 0.9m", false, 2, 0, 85, 0);
}
void test_radar_still_target_rounds_84_cm_down_to_0_8_m() {
  CHECK_RADAR("still 0.8m", false, 2, 0, 84, 0);
}
void test_radar_both_shows_the_detection_distance() {
  CHECK_RADAR("both 1.0m", false, 3, 120, 85, 100);
}
void test_radar_target_at_0_cm() { CHECK_RADAR("moving 0.0m", false, 1, 0, 0, 0); }
void test_radar_with_no_target_says_none() { CHECK_RADAR("none", false, 0, 120, 85, 100); }
void test_radar_stale_says_question_mark() { CHECK_RADAR("radar ?", true, 1, 120, 0, 0); }
void test_radar_stale_with_no_target_says_question_mark() {
  CHECK_RADAR("radar ?", true, 0, 0, 0, 0);
}
void test_radar_unknown_state_code_says_question_mark() {
  CHECK_RADAR("radar ?", false, 4, 120, 85, 100);
  CHECK_RADAR("radar ?", false, 255, 120, 85, 100);
}

void test_longest_radar_text_is_13_characters() {
  char out[kStatusTextSize];
  formatRadar(out, sizeof(out), false, 1, 65535, 65535, 65535);
  TEST_ASSERT_EQUAL_STRING("moving 655.4m", out);
  TEST_ASSERT_EQUAL_UINT32(13, strlen(out));

  formatRadar(out, sizeof(out), false, 2, 65535, 65535, 65535);
  TEST_ASSERT_TRUE(strlen(out) <= 13);
  formatRadar(out, sizeof(out), false, 3, 65535, 65535, 65535);
  TEST_ASSERT_TRUE(strlen(out) <= 13);
}

// --- Time of day -------------------------------------------------------------

void test_time_14_32() { CHECK_TIME("14:32", true, 14, 32); }
void test_time_09_05_has_leading_zeros() { CHECK_TIME("09:05", true, 9, 5); }
void test_time_midnight() { CHECK_TIME("00:00", true, 0, 0); }
void test_time_23_59() { CHECK_TIME("23:59", true, 23, 59); }
void test_time_24_00_is_invalid() { CHECK_TIME("--:--", true, 24, 0); }
void test_time_with_minute_60_is_invalid() { CHECK_TIME("--:--", true, 0, 60); }
void test_invalid_time_is_dashes() { CHECK_TIME("--:--", false, 14, 32); }

// --- Uptime ------------------------------------------------------------------

void test_uptime_3_days_4_hours_12_minutes() { CHECK_UPTIME("3d 04:12", 274320u); }
void test_uptime_zero() { CHECK_UPTIME("0d 00:00", 0u); }
void test_uptime_under_a_minute_shows_zero_minutes() { CHECK_UPTIME("0d 00:00", 59u); }
void test_uptime_one_day() { CHECK_UPTIME("1d 00:00", 86400u); }
void test_uptime_23_hours_59_minutes() { CHECK_UPTIME("0d 23:59", 86340u); }

void test_longest_uptime_fits() {
  char out[kStatusTextSize];
  formatUptime(out, sizeof(out), UINT32_MAX);
  TEST_ASSERT_EQUAL_STRING("49710d 06:28", out);
  TEST_ASSERT_TRUE(strlen(out) < kStatusTextSize);
}

// --- Short buffers -----------------------------------------------------------

void test_temperature_is_cut_in_a_4_byte_buffer_and_terminated() {
  char buffer[8];
  memset(buffer, 'X', sizeof(buffer));
  formatTemperature(buffer, 4, true, 274);
  TEST_ASSERT_EQUAL_STRING("27.", buffer);
  TEST_ASSERT_EQUAL_INT('X', buffer[4]);  // nothing written past the 4 bytes
}

void test_padding_is_cut_too_in_a_short_buffer() {
  char buffer[8];
  memset(buffer, 'X', sizeof(buffer));
  formatHumidity(buffer, 3, true, 5);  // "  5%" needs 5 bytes
  TEST_ASSERT_EQUAL_STRING("  ", buffer);
  TEST_ASSERT_EQUAL_INT('X', buffer[3]);
}

void test_a_buffer_of_one_byte_gets_an_empty_string() {
  char buffer[4];
  memset(buffer, 'X', sizeof(buffer));
  formatTime(buffer, 1, true, 14, 32);
  TEST_ASSERT_EQUAL_INT('\0', buffer[0]);
  TEST_ASSERT_EQUAL_INT('X', buffer[1]);
}

void test_a_buffer_of_zero_bytes_is_not_touched() {
  char buffer[4];
  memset(buffer, 'X', sizeof(buffer));
  formatTemperature(buffer, 0, true, 274);
  formatUptime(buffer, 0, 100);
  TEST_ASSERT_EQUAL_INT('X', buffer[0]);
}

void test_no_buffer_is_survived() {
  formatTemperature(nullptr, 16, true, 274);
  formatRadar(nullptr, 16, false, 1, 120, 0, 0);
  formatUptime(nullptr, 16, 100);
  TEST_ASSERT_TRUE(true);
}

void test_every_formatter_terminates_in_a_4_byte_buffer() {
  char buffer[8];
  const size_t size = 4;
  auto check = [&buffer]() {
    TEST_ASSERT_NOT_NULL(memchr(buffer, '\0', 4));
    TEST_ASSERT_EQUAL_INT('X', buffer[4]);
    memset(buffer, 'X', sizeof(buffer));
  };
  memset(buffer, 'X', sizeof(buffer));
  formatTemperature(buffer, size, true, 274);
  check();
  formatHumidity(buffer, size, true, 65);
  check();
  formatLux(buffer, size, true, 1230);
  check();
  formatProbe(buffer, size, true, 123);
  check();
  formatRadar(buffer, size, false, 1, 120, 0, 0);
  check();
  formatTime(buffer, size, true, 14, 32);
  check();
  formatUptime(buffer, size, 274320u);
  check();
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_temperature_27_4);
  RUN_TEST(test_temperature_minus_2_5);
  RUN_TEST(test_temperature_half_a_degree_is_padded);
  RUN_TEST(test_temperature_minus_half_a_degree);
  RUN_TEST(test_temperature_zero);
  RUN_TEST(test_temperature_highest_shown_value);
  RUN_TEST(test_temperature_lowest_shown_value);
  RUN_TEST(test_temperature_100_0_is_not_shown);
  RUN_TEST(test_temperature_minus_10_0_is_not_shown);
  RUN_TEST(test_invalid_temperature_is_dashes);
  RUN_TEST(test_humidity_65_is_padded);
  RUN_TEST(test_humidity_100);
  RUN_TEST(test_humidity_0_is_padded_twice);
  RUN_TEST(test_humidity_101_is_not_shown);
  RUN_TEST(test_humidity_below_0_is_not_shown);
  RUN_TEST(test_invalid_humidity_is_dashes);
  RUN_TEST(test_lux_3_4_has_one_decimal);
  RUN_TEST(test_lux_9_9_has_one_decimal);
  RUN_TEST(test_lux_0_0);
  RUN_TEST(test_lux_10_is_a_whole_number);
  RUN_TEST(test_lux_123_is_a_whole_number);
  RUN_TEST(test_lux_rounds_down_to_a_whole_number);
  RUN_TEST(test_lux_99999_is_the_highest_value);
  RUN_TEST(test_lux_above_99999_is_clamped);
  RUN_TEST(test_lux_far_above_99999_is_clamped);
  RUN_TEST(test_invalid_lux_is_dashes);
  RUN_TEST(test_negative_lux_is_dashes);
  RUN_TEST(test_probe_12_3);
  RUN_TEST(test_probe_minus_half_a_degree);
  RUN_TEST(test_invalid_probe_is_two_dashes_with_the_same_width);
  RUN_TEST(test_probe_out_of_the_shown_range_is_two_dashes);
  RUN_TEST(test_radar_moving_target);
  RUN_TEST(test_radar_still_target_rounds_85_cm_up_to_0_9_m);
  RUN_TEST(test_radar_still_target_rounds_84_cm_down_to_0_8_m);
  RUN_TEST(test_radar_both_shows_the_detection_distance);
  RUN_TEST(test_radar_target_at_0_cm);
  RUN_TEST(test_radar_with_no_target_says_none);
  RUN_TEST(test_radar_stale_says_question_mark);
  RUN_TEST(test_radar_stale_with_no_target_says_question_mark);
  RUN_TEST(test_radar_unknown_state_code_says_question_mark);
  RUN_TEST(test_longest_radar_text_is_13_characters);
  RUN_TEST(test_time_14_32);
  RUN_TEST(test_time_09_05_has_leading_zeros);
  RUN_TEST(test_time_midnight);
  RUN_TEST(test_time_23_59);
  RUN_TEST(test_time_24_00_is_invalid);
  RUN_TEST(test_time_with_minute_60_is_invalid);
  RUN_TEST(test_invalid_time_is_dashes);
  RUN_TEST(test_uptime_3_days_4_hours_12_minutes);
  RUN_TEST(test_uptime_zero);
  RUN_TEST(test_uptime_under_a_minute_shows_zero_minutes);
  RUN_TEST(test_uptime_one_day);
  RUN_TEST(test_uptime_23_hours_59_minutes);
  RUN_TEST(test_longest_uptime_fits);
  RUN_TEST(test_temperature_is_cut_in_a_4_byte_buffer_and_terminated);
  RUN_TEST(test_padding_is_cut_too_in_a_short_buffer);
  RUN_TEST(test_a_buffer_of_one_byte_gets_an_empty_string);
  RUN_TEST(test_a_buffer_of_zero_bytes_is_not_touched);
  RUN_TEST(test_no_buffer_is_survived);
  RUN_TEST(test_every_formatter_terminates_in_a_4_byte_buffer);
  return UNITY_END();
}
