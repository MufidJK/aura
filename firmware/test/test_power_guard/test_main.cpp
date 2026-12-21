// Unit tests of PowerGuard, the compressor protection of the IR test
// (src/hwtest/block6_ir/power_guard.cpp). Run on the computer: pio test -e native
//
// Rule (PRD SR-01, test version): at least 3 minutes (180000 ms) from AC off to
// AC on. All times are unsigned milliseconds, as millis() gives them.

#include <stdint.h>

#include <unity.h>

#include "hwtest/block6_ir/power_guard.h"

// Unity looks for these two by their C names.
extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

#define ASSERT_VERDICT(expected, actual) \
  TEST_ASSERT_EQUAL_INT_MESSAGE(static_cast<int>(expected), static_cast<int>(actual), #expected)

void test_compressor_delay_is_180000_ms() {
  TEST_ASSERT_EQUAL_UINT32(180000, kCompressorDelayMs);
}

void test_boot_with_no_off_known_allows_on_with_a_reminder() {
  PowerGuard guard;
  const SendCheck check = guard.check(AcPower::On, false, 0);
  ASSERT_VERDICT(SendVerdict::AllowedNoOffKnown, check.verdict);
  TEST_ASSERT_TRUE(check.allowed());
}

void test_off_is_always_allowed() {
  PowerGuard guard;
  ASSERT_VERDICT(SendVerdict::Allowed, guard.check(AcPower::Off, false, 0).verdict);
  // Also right after another OFF, and without force.
  guard.record(AcPower::Off, 1000);
  const SendCheck check = guard.check(AcPower::Off, false, 1000);
  ASSERT_VERDICT(SendVerdict::Allowed, check.verdict);
  TEST_ASSERT_TRUE(check.allowed());
}

void test_unknown_without_force_is_refused() {
  PowerGuard guard;
  const SendCheck check = guard.check(AcPower::Unknown, false, 0);
  ASSERT_VERDICT(SendVerdict::RefusedUnknown, check.verdict);
  TEST_ASSERT_FALSE(check.allowed());
}

void test_unknown_with_force_is_allowed_with_a_warning() {
  PowerGuard guard;
  const SendCheck check = guard.check(AcPower::Unknown, true, 0);
  ASSERT_VERDICT(SendVerdict::AllowedForced, check.verdict);
  TEST_ASSERT_TRUE(check.allowed());
}

void test_on_60_seconds_after_off_is_refused_with_120000_ms_left() {
  PowerGuard guard;
  guard.record(AcPower::Off, 1000);
  const SendCheck check = guard.check(AcPower::On, false, 1000 + 60000);
  ASSERT_VERDICT(SendVerdict::RefusedTooSoon, check.verdict);
  TEST_ASSERT_FALSE(check.allowed());
  TEST_ASSERT_EQUAL_UINT32(120000, check.remainingMs);
}

void test_force_does_not_shorten_the_wait() {
  PowerGuard guard;
  guard.record(AcPower::Off, 1000);
  const SendCheck check = guard.check(AcPower::On, true, 1000 + 60000);
  ASSERT_VERDICT(SendVerdict::RefusedTooSoon, check.verdict);
  TEST_ASSERT_EQUAL_UINT32(120000, check.remainingMs);
}

void test_on_at_179999_ms_is_refused_with_1_ms_left() {
  PowerGuard guard;
  guard.record(AcPower::Off, 1000);
  const SendCheck check = guard.check(AcPower::On, false, 1000 + 179999);
  ASSERT_VERDICT(SendVerdict::RefusedTooSoon, check.verdict);
  TEST_ASSERT_EQUAL_UINT32(1, check.remainingMs);
}

void test_on_at_exactly_180_seconds_is_allowed() {
  PowerGuard guard;
  guard.record(AcPower::Off, 1000);
  const SendCheck check = guard.check(AcPower::On, false, 1000 + 180000);
  ASSERT_VERDICT(SendVerdict::Allowed, check.verdict);
  TEST_ASSERT_TRUE(check.allowed());
}

void test_second_off_restarts_the_wait() {
  PowerGuard guard;
  guard.record(AcPower::Off, 0);
  guard.record(AcPower::Off, 100000);
  // 200 s after the first OFF, but only 100 s after the second.
  const SendCheck check = guard.check(AcPower::On, false, 200000);
  ASSERT_VERDICT(SendVerdict::RefusedTooSoon, check.verdict);
  TEST_ASSERT_EQUAL_UINT32(80000, check.remainingMs);
}

void test_unknown_record_changes_nothing() {
  PowerGuard guard;
  guard.record(AcPower::Off, 1000);
  guard.record(AcPower::Unknown, 50000);
  TEST_ASSERT_TRUE(guard.lastPower() == AcPower::Off);
  TEST_ASSERT_EQUAL_UINT32(1000, guard.lastPowerMs());
  // The wait still counts from the OFF at 1000, not from the unknown at 50000.
  ASSERT_VERDICT(SendVerdict::Allowed, guard.check(AcPower::On, false, 1000 + 180000).verdict);
}

void test_on_after_the_wait_is_recorded() {
  PowerGuard guard;
  guard.record(AcPower::Off, 0);
  guard.record(AcPower::On, 180000);
  TEST_ASSERT_TRUE(guard.lastPower() == AcPower::On);
  TEST_ASSERT_EQUAL_UINT32(180000, guard.lastPowerMs());
}

void test_recording_on_does_not_restart_the_wait() {
  PowerGuard guard;
  guard.record(AcPower::Off, 0);
  guard.record(AcPower::On, 180000);
  // Another ON a moment later is still more than 3 minutes after the OFF.
  ASSERT_VERDICT(SendVerdict::Allowed, guard.check(AcPower::On, false, 181000).verdict);
}

void test_on_refused_across_the_millis_wrap() {
  const uint32_t offAt = 4294907296u;  // 60000 ms before the wrap
  PowerGuard guard;
  guard.record(AcPower::Off, offAt);
  const SendCheck check = guard.check(AcPower::On, false, 0);  // 60 s after the OFF
  ASSERT_VERDICT(SendVerdict::RefusedTooSoon, check.verdict);
  TEST_ASSERT_EQUAL_UINT32(120000, check.remainingMs);
}

void test_on_allowed_180_seconds_after_off_across_the_millis_wrap() {
  const uint32_t offAt = 4294907296u;  // 60000 ms before the wrap
  PowerGuard guard;
  guard.record(AcPower::Off, offAt);
  const SendCheck early = guard.check(AcPower::On, false, 119999);
  ASSERT_VERDICT(SendVerdict::RefusedTooSoon, early.verdict);
  TEST_ASSERT_EQUAL_UINT32(1, early.remainingMs);
  ASSERT_VERDICT(SendVerdict::Allowed, guard.check(AcPower::On, false, 120000).verdict);
}

void test_off_at_time_zero_counts() {
  PowerGuard guard;
  guard.record(AcPower::Off, 0);
  const SendCheck early = guard.check(AcPower::On, false, 100);
  ASSERT_VERDICT(SendVerdict::RefusedTooSoon, early.verdict);
  TEST_ASSERT_EQUAL_UINT32(179900, early.remainingMs);
  ASSERT_VERDICT(SendVerdict::Allowed, guard.check(AcPower::On, false, 180000).verdict);
}

void test_on_heard_with_no_off_known_still_gives_the_reminder() {
  PowerGuard guard;
  guard.record(AcPower::On, 5000);
  TEST_ASSERT_TRUE(guard.lastPower() == AcPower::On);
  ASSERT_VERDICT(SendVerdict::AllowedNoOffKnown, guard.check(AcPower::On, false, 6000).verdict);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_compressor_delay_is_180000_ms);
  RUN_TEST(test_boot_with_no_off_known_allows_on_with_a_reminder);
  RUN_TEST(test_off_is_always_allowed);
  RUN_TEST(test_unknown_without_force_is_refused);
  RUN_TEST(test_unknown_with_force_is_allowed_with_a_warning);
  RUN_TEST(test_on_60_seconds_after_off_is_refused_with_120000_ms_left);
  RUN_TEST(test_force_does_not_shorten_the_wait);
  RUN_TEST(test_on_at_179999_ms_is_refused_with_1_ms_left);
  RUN_TEST(test_on_at_exactly_180_seconds_is_allowed);
  RUN_TEST(test_second_off_restarts_the_wait);
  RUN_TEST(test_unknown_record_changes_nothing);
  RUN_TEST(test_on_after_the_wait_is_recorded);
  RUN_TEST(test_recording_on_does_not_restart_the_wait);
  RUN_TEST(test_on_refused_across_the_millis_wrap);
  RUN_TEST(test_on_allowed_180_seconds_after_off_across_the_millis_wrap);
  RUN_TEST(test_off_at_time_zero_counts);
  RUN_TEST(test_on_heard_with_no_off_known_still_gives_the_reminder);
  return UNITY_END();
}
