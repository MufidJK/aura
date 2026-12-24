// Unit tests of the NTP-to-RTC decision (lib/aura_net/clock_sync.cpp). Run on the
// computer: pio test -e native
//
// When the SNTP client has the time, the application sets the RTC only if the RTC is
// not set, or if it differs by more than 2 seconds. An NTP time outside the years the
// clock accepts is never used.

#include <stdint.h>

#include <unity.h>

#include "clock_sync.h"
#include "time_command.h"

// Unity looks for these two by their C names.
extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {
constexpr uint32_t kNow = 1798790400;  // 2027-01-01 08:00:00 UTC, an ordinary value
}

void test_the_limit_is_two_seconds() {
  TEST_ASSERT_EQUAL_UINT32(2, kRtcMaxDriftS);
}

void test_a_clock_that_is_not_set_is_set() {
  TEST_ASSERT_TRUE(decideRtcCorrection(false, 0, kNow) == RtcCorrection::SetBecauseNotSet);
  // The number of an invalid reading means nothing.
  TEST_ASSERT_TRUE(decideRtcCorrection(false, kNow, kNow) == RtcCorrection::SetBecauseNotSet);
}

void test_the_same_time_is_kept() {
  TEST_ASSERT_TRUE(decideRtcCorrection(true, kNow, kNow) == RtcCorrection::Keep);
}

void test_a_difference_of_up_to_two_seconds_is_kept_either_way() {
  TEST_ASSERT_TRUE(decideRtcCorrection(true, kNow + 1, kNow) == RtcCorrection::Keep);
  TEST_ASSERT_TRUE(decideRtcCorrection(true, kNow + 2, kNow) == RtcCorrection::Keep);
  TEST_ASSERT_TRUE(decideRtcCorrection(true, kNow - 1, kNow) == RtcCorrection::Keep);
  TEST_ASSERT_TRUE(decideRtcCorrection(true, kNow - 2, kNow) == RtcCorrection::Keep);
}

void test_a_difference_of_three_seconds_is_corrected_either_way() {
  TEST_ASSERT_TRUE(decideRtcCorrection(true, kNow + 3, kNow) == RtcCorrection::SetBecauseDrift);
  TEST_ASSERT_TRUE(decideRtcCorrection(true, kNow - 3, kNow) == RtcCorrection::SetBecauseDrift);
}

void test_a_big_difference_is_corrected() {
  TEST_ASSERT_TRUE(decideRtcCorrection(true, kNow - 86400, kNow) == RtcCorrection::SetBecauseDrift);
  TEST_ASSERT_TRUE(decideRtcCorrection(true, kNow + 86400, kNow) == RtcCorrection::SetBecauseDrift);
}

void test_the_difference_does_not_wrap_at_the_ends_of_the_range() {
  TEST_ASSERT_TRUE(decideRtcCorrection(true, UINT32_MAX, kNow) == RtcCorrection::SetBecauseDrift);
  TEST_ASSERT_TRUE(decideRtcCorrection(true, 0, kNow) == RtcCorrection::SetBecauseDrift);
}

void test_the_ntp_time_must_be_inside_the_years_the_clock_accepts() {
  TEST_ASSERT_TRUE(decideRtcCorrection(true, kNow, kMinPlausibleUtc - 1) == RtcCorrection::IgnoreNtpTime);
  TEST_ASSERT_TRUE(decideRtcCorrection(true, kNow, kMaxPlausibleUtc + 1) == RtcCorrection::IgnoreNtpTime);
  TEST_ASSERT_TRUE(decideRtcCorrection(true, kNow, 0) == RtcCorrection::IgnoreNtpTime);
  TEST_ASSERT_TRUE(decideRtcCorrection(true, kNow, UINT32_MAX) == RtcCorrection::IgnoreNtpTime);
}

void test_an_implausible_ntp_time_is_not_used_even_when_the_clock_is_not_set() {
  TEST_ASSERT_TRUE(decideRtcCorrection(false, 0, 0) == RtcCorrection::IgnoreNtpTime);
  TEST_ASSERT_TRUE(decideRtcCorrection(false, 0, kMaxPlausibleUtc + 1) == RtcCorrection::IgnoreNtpTime);
}

void test_the_edges_of_the_plausible_range_are_accepted() {
  TEST_ASSERT_TRUE(decideRtcCorrection(false, 0, kMinPlausibleUtc) == RtcCorrection::SetBecauseNotSet);
  TEST_ASSERT_TRUE(decideRtcCorrection(false, 0, kMaxPlausibleUtc) == RtcCorrection::SetBecauseNotSet);
}

void test_the_plausible_range_is_the_years_of_the_time_command() {
  // The clock library accepts kMinClockYear to kMaxClockYear: the same years here.
  const CivilTime first = civilFromUnix(kMinPlausibleUtc);
  TEST_ASSERT_EQUAL_UINT16(kMinClockYear, first.year);
  TEST_ASSERT_EQUAL_UINT8(1, first.month);
  TEST_ASSERT_EQUAL_UINT8(1, first.day);
  TEST_ASSERT_EQUAL_UINT8(0, first.hour);
  const CivilTime last = civilFromUnix(kMaxPlausibleUtc);
  TEST_ASSERT_EQUAL_UINT16(kMaxClockYear, last.year);
  TEST_ASSERT_EQUAL_UINT8(12, last.month);
  TEST_ASSERT_EQUAL_UINT8(31, last.day);
  TEST_ASSERT_EQUAL_UINT8(23, last.hour);
  TEST_ASSERT_EQUAL_UINT8(59, last.second);
  const CivilTime before = civilFromUnix(kMinPlausibleUtc - 1);
  TEST_ASSERT_EQUAL_UINT16(kMinClockYear - 1, before.year);
  const CivilTime after = civilFromUnix(kMaxPlausibleUtc + 1);
  TEST_ASSERT_EQUAL_UINT16(kMaxClockYear + 1, after.year);
}

void test_every_correction_has_its_own_text() {
  TEST_ASSERT_EQUAL_STRING("keep", rtcCorrectionText(RtcCorrection::Keep));
  TEST_ASSERT_EQUAL_STRING("not set", rtcCorrectionText(RtcCorrection::SetBecauseNotSet));
  TEST_ASSERT_EQUAL_STRING("drift", rtcCorrectionText(RtcCorrection::SetBecauseDrift));
  TEST_ASSERT_EQUAL_STRING("implausible", rtcCorrectionText(RtcCorrection::IgnoreNtpTime));
  TEST_ASSERT_EQUAL_STRING("?", rtcCorrectionText(static_cast<RtcCorrection>(200)));
}

void test_only_the_two_set_decisions_write_the_clock() {
  TEST_ASSERT_FALSE(rtcCorrectionSetsClock(RtcCorrection::Keep));
  TEST_ASSERT_TRUE(rtcCorrectionSetsClock(RtcCorrection::SetBecauseNotSet));
  TEST_ASSERT_TRUE(rtcCorrectionSetsClock(RtcCorrection::SetBecauseDrift));
  TEST_ASSERT_FALSE(rtcCorrectionSetsClock(RtcCorrection::IgnoreNtpTime));
  TEST_ASSERT_FALSE(rtcCorrectionSetsClock(static_cast<RtcCorrection>(200)));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_the_limit_is_two_seconds);
  RUN_TEST(test_a_clock_that_is_not_set_is_set);
  RUN_TEST(test_the_same_time_is_kept);
  RUN_TEST(test_a_difference_of_up_to_two_seconds_is_kept_either_way);
  RUN_TEST(test_a_difference_of_three_seconds_is_corrected_either_way);
  RUN_TEST(test_a_big_difference_is_corrected);
  RUN_TEST(test_the_difference_does_not_wrap_at_the_ends_of_the_range);
  RUN_TEST(test_the_ntp_time_must_be_inside_the_years_the_clock_accepts);
  RUN_TEST(test_an_implausible_ntp_time_is_not_used_even_when_the_clock_is_not_set);
  RUN_TEST(test_the_edges_of_the_plausible_range_are_accepted);
  RUN_TEST(test_the_plausible_range_is_the_years_of_the_time_command);
  RUN_TEST(test_every_correction_has_its_own_text);
  RUN_TEST(test_only_the_two_set_decisions_write_the_clock);
  return UNITY_END();
}
