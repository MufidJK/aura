// Unit tests of the "time YYYY-MM-DD HH:MM:SS" command and the calendar
// arithmetic behind it (lib/aura_clock/time_command.cpp). Run on the computer:
// pio test -e native
//
// The command is typed in WIB (UTC+7) and gives UTC Unix time. The expected
// Unix times below were worked out with Python (calendar.timegm), not with the
// code under test.

#include <stdint.h>
#include <stdio.h>

#include <unity.h>

#include "time_command.h"

// Unity looks for these two by their C names.
extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

constexpr uint32_t kUntouched = 0xDEADBEEFu;

// The line must be refused, and utcSeconds must not change.
void assertRefused(const char *line) {
  uint32_t utc = kUntouched;
  TEST_ASSERT_FALSE_MESSAGE(parseTimeCommand(line, utc), line != nullptr ? line : "(null)");
  TEST_ASSERT_EQUAL_HEX32(kUntouched, utc);
}

// The line must be accepted and give this UTC Unix time.
void assertParses(const char *line, uint32_t expectedUtc) {
  uint32_t utc = kUntouched;
  TEST_ASSERT_TRUE_MESSAGE(parseTimeCommand(line, utc), line);
  TEST_ASSERT_EQUAL_UINT32_MESSAGE(expectedUtc, utc, line);
}

}  // namespace

// --- Accepted lines ----------------------------------------------------------

void test_wib_morning_gives_the_utc_unix_time() {
  assertParses("time 2026-12-22 09:30:00", 1797906600u);
}

void test_early_wib_morning_rolls_the_utc_day_back() {
  // 06:59:59 WIB is 23:59:59 UTC of the day before.
  assertParses("time 2024-01-01 06:59:59", 1704067199u);
}

void test_wib_07_00_00_is_midnight_utc() {
  assertParses("time 2024-01-01 07:00:00", 1704067200u);
}

void test_leap_day_of_2028_is_accepted() {
  assertParses("time 2028-02-29 00:00:00", 1835370000u);
}

void test_last_second_of_2099_is_accepted() {
  assertParses("time 2099-12-31 23:59:59", 4102419599u);
}

void test_first_year_2024_is_accepted() {
  uint32_t utc = kUntouched;
  TEST_ASSERT_TRUE(parseTimeCommand("time 2024-01-01 00:00:00", utc));
  TEST_ASSERT_EQUAL_UINT32(1704042000u, utc);
}

// --- Refused values ----------------------------------------------------------

void test_29_february_of_a_non_leap_year_is_refused() {
  assertRefused("time 2027-02-29 12:00:00");
}

void test_30_february_is_refused() {
  assertRefused("time 2028-02-30 12:00:00");
}

void test_year_2100_is_refused() {
  assertRefused("time 2100-01-01 00:00:00");
}

void test_year_2023_is_refused() {
  assertRefused("time 2023-12-31 23:59:59");
}

void test_31_april_is_refused() {
  assertRefused("time 2026-04-31 12:00:00");
}

void test_month_0_is_refused() {
  assertRefused("time 2026-00-15 12:00:00");
}

void test_month_13_is_refused() {
  assertRefused("time 2026-13-15 12:00:00");
}

void test_day_0_is_refused() {
  assertRefused("time 2026-12-00 12:00:00");
}

void test_day_32_is_refused() {
  assertRefused("time 2026-12-32 12:00:00");
}

void test_hour_24_is_refused() {
  assertRefused("time 2026-12-22 24:00:00");
}

void test_minute_60_is_refused() {
  assertRefused("time 2026-12-22 12:60:00");
}

void test_second_60_is_refused() {
  assertRefused("time 2026-12-22 12:30:60");
}

// --- Refused formats ---------------------------------------------------------

void test_hour_with_one_digit_is_refused() {
  assertRefused("time 2026-12-22 9:30:00");
}

void test_other_numbers_with_one_digit_are_refused() {
  assertRefused("time 2026-1-22 09:30:00");
  assertRefused("time 2026-12-2 09:30:00");
  assertRefused("time 2026-12-22 09:3:00");
  assertRefused("time 2026-12-22 09:30:0");
}

void test_year_with_two_digits_is_refused() {
  assertRefused("time 26-12-22 09:30:00");
}

void test_trailing_space_is_refused() {
  assertRefused("time 2026-12-22 09:30:00 ");
}

void test_extra_character_at_the_end_is_refused() {
  assertRefused("time 2026-12-22 09:30:000");
}

void test_leading_space_is_refused() {
  assertRefused(" time 2026-12-22 09:30:00");
}

void test_double_space_after_the_word_is_refused() {
  assertRefused("time  2026-12-22 09:30:00");
}

void test_double_space_between_date_and_time_is_refused() {
  assertRefused("time 2026-12-22  09:30:00");
}

void test_capital_letter_in_the_command_word_is_refused() {
  assertRefused("Time 2026-12-22 09:30:00");
}

void test_other_command_word_is_refused() {
  assertRefused("date 2026-12-22 09:30:00");
}

void test_slashes_in_the_date_are_refused() {
  assertRefused("time 2026/12/22 09:30:00");
}

void test_dots_in_the_time_are_refused() {
  assertRefused("time 2026-12-22 09.30.00");
}

void test_letters_instead_of_digits_are_refused() {
  assertRefused("time 20x6-12-22 09:30:00");
}

void test_line_without_the_seconds_is_refused() {
  assertRefused("time 2026-12-22 09:30");
}

void test_command_word_alone_is_refused() {
  assertRefused("time");
  assertRefused("time ");
}

void test_empty_line_is_refused() {
  assertRefused("");
}

void test_null_line_is_refused() {
  assertRefused(nullptr);
}

// --- Calendar ----------------------------------------------------------------

void test_leap_years() {
  TEST_ASSERT_TRUE(isLeapYear(2024));
  TEST_ASSERT_TRUE(isLeapYear(2028));
  TEST_ASSERT_TRUE(isLeapYear(2000));  // divisible by 400
  TEST_ASSERT_FALSE(isLeapYear(2023));
  TEST_ASSERT_FALSE(isLeapYear(2100));  // divisible by 100, not by 400
  TEST_ASSERT_FALSE(isLeapYear(1900));
}

void test_days_in_every_month() {
  const uint8_t expected[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  for (uint8_t month = 1; month <= 12; month++) {
    TEST_ASSERT_EQUAL_UINT8(expected[month - 1], daysInMonth(2025, month));
  }
}

void test_february_has_29_days_in_a_leap_year() {
  TEST_ASSERT_EQUAL_UINT8(29, daysInMonth(2024, 2));
  TEST_ASSERT_EQUAL_UINT8(28, daysInMonth(2100, 2));
}

void test_days_in_a_month_outside_1_to_12_is_zero() {
  TEST_ASSERT_EQUAL_UINT8(0, daysInMonth(2025, 0));
  TEST_ASSERT_EQUAL_UINT8(0, daysInMonth(2025, 13));
}

void test_wib_is_utc_plus_7_hours() {
  TEST_ASSERT_EQUAL_UINT32(1000u + 25200u, wibFromUtc(1000u));
}

namespace {

struct KnownDate {
  uint32_t unixSeconds;
  uint16_t year;
  uint8_t month, day, hour, minute, second;
};

// Unix times from Python's calendar.timegm: leap days, year ends, the century
// rule of 2100, and the first and last moments that the clock handles.
const KnownDate kKnownDates[] = {
    {0u, 1970, 1, 1, 0, 0, 0},
    {951825600u, 2000, 2, 29, 12, 0, 0},
    {951868800u, 2000, 3, 1, 0, 0, 0},
    {1709164799u, 2024, 2, 28, 23, 59, 59},
    {1709164800u, 2024, 2, 29, 0, 0, 0},
    {1709251199u, 2024, 2, 29, 23, 59, 59},
    {1709251200u, 2024, 3, 1, 0, 0, 0},
    {1735689599u, 2024, 12, 31, 23, 59, 59},
    {1735689600u, 2025, 1, 1, 0, 0, 0},
    {1740787199u, 2025, 2, 28, 23, 59, 59},
    {1740787200u, 2025, 3, 1, 0, 0, 0},
    {1797906600u, 2026, 12, 22, 2, 30, 0},
    {1835440496u, 2028, 2, 29, 12, 34, 56},
    {3981333600u, 2096, 2, 29, 6, 0, 0},
    {4102444799u, 2099, 12, 31, 23, 59, 59},
    {4107542399u, 2100, 2, 28, 23, 59, 59},
    {4107542400u, 2100, 3, 1, 0, 0, 0},
    {4294967295u, 2106, 2, 7, 6, 28, 15},
};

}  // namespace

void test_civil_time_matches_a_table_of_known_dates() {
  for (const KnownDate &known : kKnownDates) {
    char message[40];
    snprintf(message, sizeof(message), "unix %lu", static_cast<unsigned long>(known.unixSeconds));
    const CivilTime civil = civilFromUnix(known.unixSeconds);
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(known.year, civil.year, message);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(known.month, civil.month, message);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(known.day, civil.day, message);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(known.hour, civil.hour, message);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(known.minute, civil.minute, message);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(known.second, civil.second, message);
  }
}

void test_round_trip_utc_to_wib_text_and_back_for_every_day_of_the_clock_range() {
  // From the first UTC second of 2024 to the last second before 2100 in WIB. The
  // step is one second short of a day, so the time of day changes every step.
  const uint32_t first = 1704067200u;  // 2024-01-01 00:00:00 UTC
  const uint32_t last = 4102444800u - 25200u;  // 2100-01-01 00:00:00 WIB
  int checked = 0;
  for (uint32_t utc = first; utc < last; utc += 86399u) {
    const CivilTime wib = civilFromUnix(wibFromUtc(utc));
    char line[40];
    snprintf(line, sizeof(line), "time %04u-%02u-%02u %02u:%02u:%02u",
             static_cast<unsigned>(wib.year), static_cast<unsigned>(wib.month),
             static_cast<unsigned>(wib.day), static_cast<unsigned>(wib.hour),
             static_cast<unsigned>(wib.minute), static_cast<unsigned>(wib.second));
    uint32_t parsed = kUntouched;
    TEST_ASSERT_TRUE_MESSAGE(parseTimeCommand(line, parsed), line);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(utc, parsed, line);
    checked++;
  }
  TEST_ASSERT_TRUE(checked > 27000);
}

void test_round_trip_for_every_calendar_day_at_the_last_second() {
  // Every date from 2024-01-01 to 2099-12-31, at 23:59:59 WIB.
  int days = 0;
  for (uint16_t year = kMinClockYear; year <= kMaxClockYear; year++) {
    for (uint8_t month = 1; month <= 12; month++) {
      for (uint8_t day = 1; day <= daysInMonth(year, month); day++) {
        char line[40];
        snprintf(line, sizeof(line), "time %04u-%02u-%02u 23:59:59", static_cast<unsigned>(year),
                 static_cast<unsigned>(month), static_cast<unsigned>(day));
        uint32_t utc = kUntouched;
        TEST_ASSERT_TRUE_MESSAGE(parseTimeCommand(line, utc), line);

        const CivilTime wib = civilFromUnix(wibFromUtc(utc));
        TEST_ASSERT_EQUAL_UINT16_MESSAGE(year, wib.year, line);
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(month, wib.month, line);
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(day, wib.day, line);
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(23, wib.hour, line);
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(59, wib.minute, line);
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(59, wib.second, line);
        days++;
      }
    }
  }
  // 76 years, 19 of them leap years (2024, 2028, ..., 2096).
  TEST_ASSERT_EQUAL_INT(76 * 365 + 19, days);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_wib_morning_gives_the_utc_unix_time);
  RUN_TEST(test_early_wib_morning_rolls_the_utc_day_back);
  RUN_TEST(test_wib_07_00_00_is_midnight_utc);
  RUN_TEST(test_leap_day_of_2028_is_accepted);
  RUN_TEST(test_last_second_of_2099_is_accepted);
  RUN_TEST(test_first_year_2024_is_accepted);
  RUN_TEST(test_29_february_of_a_non_leap_year_is_refused);
  RUN_TEST(test_30_february_is_refused);
  RUN_TEST(test_year_2100_is_refused);
  RUN_TEST(test_year_2023_is_refused);
  RUN_TEST(test_31_april_is_refused);
  RUN_TEST(test_month_0_is_refused);
  RUN_TEST(test_month_13_is_refused);
  RUN_TEST(test_day_0_is_refused);
  RUN_TEST(test_day_32_is_refused);
  RUN_TEST(test_hour_24_is_refused);
  RUN_TEST(test_minute_60_is_refused);
  RUN_TEST(test_second_60_is_refused);
  RUN_TEST(test_hour_with_one_digit_is_refused);
  RUN_TEST(test_other_numbers_with_one_digit_are_refused);
  RUN_TEST(test_year_with_two_digits_is_refused);
  RUN_TEST(test_trailing_space_is_refused);
  RUN_TEST(test_extra_character_at_the_end_is_refused);
  RUN_TEST(test_leading_space_is_refused);
  RUN_TEST(test_double_space_after_the_word_is_refused);
  RUN_TEST(test_double_space_between_date_and_time_is_refused);
  RUN_TEST(test_capital_letter_in_the_command_word_is_refused);
  RUN_TEST(test_other_command_word_is_refused);
  RUN_TEST(test_slashes_in_the_date_are_refused);
  RUN_TEST(test_dots_in_the_time_are_refused);
  RUN_TEST(test_letters_instead_of_digits_are_refused);
  RUN_TEST(test_line_without_the_seconds_is_refused);
  RUN_TEST(test_command_word_alone_is_refused);
  RUN_TEST(test_empty_line_is_refused);
  RUN_TEST(test_null_line_is_refused);
  RUN_TEST(test_leap_years);
  RUN_TEST(test_days_in_every_month);
  RUN_TEST(test_february_has_29_days_in_a_leap_year);
  RUN_TEST(test_days_in_a_month_outside_1_to_12_is_zero);
  RUN_TEST(test_wib_is_utc_plus_7_hours);
  RUN_TEST(test_civil_time_matches_a_table_of_known_dates);
  RUN_TEST(test_round_trip_utc_to_wib_text_and_back_for_every_day_of_the_clock_range);
  RUN_TEST(test_round_trip_for_every_calendar_day_at_the_last_second);
  return UNITY_END();
}
