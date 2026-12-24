// Unit tests of PresenceTracker (lib/aura_presence/). Run on the computer:
// pio test -e native
//
// All times are unsigned milliseconds, as millis() gives them. The tests pass the
// time in, so they control the clock. The rules under test are the ones written at
// the top of presence.h (approved by Raden, 24 Dec 2026).

#include <stdint.h>

#include <unity.h>

#include "presence.h"

// Unity looks for these two by their C names.
extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

constexpr uint32_t kMinute = 60u * 1000u;
constexpr uint32_t kTimeout = 15u * kMinute;  // the default of FR-08 and SR-06

// The three inputs of one update().
const PresenceInput kUartTarget = {true, true, false};   // fresh report, with a target
const PresenceInput kUartNoTarget = {true, false, false};  // fresh report, no target, OUT LOW
const PresenceInput kOutOnly = {false, false, true};     // UART stale, OUT HIGH
const PresenceInput kNothing = {false, false, false};    // UART stale, OUT LOW

// A tracker that has been begun at startMs.
struct Fixture {
  PresenceTracker tracker;
  explicit Fixture(uint32_t startMs = 0, uint32_t timeoutMs = kTimeout) : tracker(timeoutMs) {
    tracker.begin(startMs);
  }
};

}  // namespace

// --- Start ---------------------------------------------------------------------

void test_a_new_tracker_starts_unknown() {
  Fixture f;
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Unknown),
                          static_cast<uint8_t>(f.tracker.state()));
}

void test_a_new_tracker_has_never_seen_a_target_and_has_no_changes() {
  Fixture f;
  TEST_ASSERT_FALSE(f.tracker.everSawTarget());
  TEST_ASSERT_FALSE(f.tracker.targetSeen());
  TEST_ASSERT_FALSE(f.tracker.degraded());
  TEST_ASSERT_EQUAL_UINT32(0, f.tracker.changeCount());
}

void test_the_default_timeout_given_to_the_constructor_is_kept() {
  Fixture f(0, 7 * kMinute);
  TEST_ASSERT_EQUAL_UINT32(7 * kMinute, f.tracker.emptyTimeoutMs());
}

// --- Unknown -------------------------------------------------------------------

void test_unknown_becomes_occupied_on_a_uart_target() {
  Fixture f;
  TEST_ASSERT_TRUE(f.tracker.update(kUartTarget, 100));
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Occupied),
                          static_cast<uint8_t>(f.tracker.state()));
  TEST_ASSERT_TRUE(f.tracker.targetSeen());
  TEST_ASSERT_TRUE(f.tracker.everSawTarget());
}

void test_unknown_becomes_occupied_on_out_high_while_the_uart_is_stale() {
  Fixture f;
  TEST_ASSERT_TRUE(f.tracker.update(kOutOnly, 100));
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Occupied),
                          static_cast<uint8_t>(f.tracker.state()));
}

void test_unknown_stays_unknown_one_millisecond_before_the_timeout() {
  Fixture f(1000);
  TEST_ASSERT_FALSE(f.tracker.update(kUartNoTarget, 1000 + kTimeout - 1));
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Unknown),
                          static_cast<uint8_t>(f.tracker.state()));
}

void test_unknown_becomes_empty_at_exactly_the_timeout_since_begin() {
  Fixture f(1000);
  TEST_ASSERT_TRUE(f.tracker.update(kUartNoTarget, 1000 + kTimeout));
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Empty),
                          static_cast<uint8_t>(f.tracker.state()));
}

void test_unknown_with_only_stale_data_and_out_low_still_becomes_empty_after_the_timeout() {
  Fixture f;
  TEST_ASSERT_FALSE(f.tracker.update(kNothing, kTimeout - 1));
  TEST_ASSERT_TRUE(f.tracker.update(kNothing, kTimeout));
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Empty),
                          static_cast<uint8_t>(f.tracker.state()));
}

// --- Occupied and Leaving -------------------------------------------------------

void test_occupied_becomes_leaving_on_the_first_update_without_a_target() {
  Fixture f;
  f.tracker.update(kUartTarget, 1000);
  TEST_ASSERT_TRUE(f.tracker.update(kUartNoTarget, 1500));
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Leaving),
                          static_cast<uint8_t>(f.tracker.state()));
}

void test_update_returns_true_once_and_false_for_the_same_state_after_that() {
  Fixture f;
  TEST_ASSERT_TRUE(f.tracker.update(kUartTarget, 1000));    // Unknown -> Occupied
  TEST_ASSERT_FALSE(f.tracker.update(kUartTarget, 1100));   // still Occupied
  TEST_ASSERT_TRUE(f.tracker.update(kUartNoTarget, 1200));  // Occupied -> Leaving
  TEST_ASSERT_FALSE(f.tracker.update(kUartNoTarget, 1300)); // still Leaving
}

void test_leaving_becomes_occupied_when_the_target_returns() {
  Fixture f;
  f.tracker.update(kUartTarget, 1000);
  f.tracker.update(kUartNoTarget, 2000);
  TEST_ASSERT_TRUE(f.tracker.update(kUartTarget, 2000 + 5 * kMinute));
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Occupied),
                          static_cast<uint8_t>(f.tracker.state()));
}

void test_leaving_stays_leaving_one_millisecond_before_the_timeout_after_the_last_target() {
  Fixture f;
  f.tracker.update(kUartTarget, 1000);  // the last update with a target
  f.tracker.update(kUartNoTarget, 5000);
  TEST_ASSERT_FALSE(f.tracker.update(kUartNoTarget, 1000 + kTimeout - 1));
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Leaving),
                          static_cast<uint8_t>(f.tracker.state()));
}

void test_leaving_becomes_empty_at_exactly_the_timeout_after_the_last_target() {
  Fixture f;
  f.tracker.update(kUartTarget, 1000);  // the last update with a target
  f.tracker.update(kUartNoTarget, 5000);
  TEST_ASSERT_TRUE(f.tracker.update(kUartNoTarget, 1000 + kTimeout));
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Empty),
                          static_cast<uint8_t>(f.tracker.state()));
}

void test_a_still_sleeper_who_vanishes_for_5_minutes_again_and_again_is_never_empty() {
  Fixture f;
  uint32_t now = 0;
  f.tracker.update(kUartTarget, now);
  // One hour, with a 15-minute timeout: 5 minutes lost, back for one update, repeated.
  for (int round = 0; round < 12; round++) {
    for (int step = 1; step <= 5; step++) {
      now += kMinute;
      f.tracker.update(kUartNoTarget, now);
      TEST_ASSERT_NOT_EQUAL(static_cast<uint8_t>(PresenceState::Empty),
                            static_cast<uint8_t>(f.tracker.state()));
    }
    now += 1;  // the target comes back
    f.tracker.update(kUartTarget, now);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Occupied),
                            static_cast<uint8_t>(f.tracker.state()));
  }
  TEST_ASSERT_TRUE(now >= 60 * kMinute);
}

void test_a_target_that_returns_restarts_the_timeout() {
  Fixture f;
  f.tracker.update(kUartTarget, 0);
  f.tracker.update(kUartNoTarget, 1000);
  f.tracker.update(kUartTarget, 10 * kMinute);  // back, restarts the count
  f.tracker.update(kUartNoTarget, 10 * kMinute + 1000);
  // 15 minutes after the FIRST target would be Empty; it is only 5 after the last one.
  f.tracker.update(kUartNoTarget, kTimeout);
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Leaving),
                          static_cast<uint8_t>(f.tracker.state()));
  TEST_ASSERT_FALSE(f.tracker.update(kUartNoTarget, 10 * kMinute + kTimeout - 1));
  TEST_ASSERT_TRUE(f.tracker.update(kUartNoTarget, 10 * kMinute + kTimeout));
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Empty),
                          static_cast<uint8_t>(f.tracker.state()));
}

// --- Empty ---------------------------------------------------------------------

void test_empty_becomes_occupied_on_one_target_update() {
  Fixture f;
  f.tracker.update(kUartNoTarget, kTimeout);  // Unknown -> Empty
  TEST_ASSERT_TRUE(f.tracker.update(kUartTarget, kTimeout + 10));
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Occupied),
                          static_cast<uint8_t>(f.tracker.state()));
}

void test_empty_never_goes_back_to_leaving() {
  Fixture f;
  f.tracker.update(kUartNoTarget, kTimeout);  // Empty
  for (uint32_t i = 1; i <= 5; i++) {
    TEST_ASSERT_FALSE(f.tracker.update(kUartNoTarget, kTimeout + i * kMinute));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Empty),
                            static_cast<uint8_t>(f.tracker.state()));
  }
}

// --- The two sources -------------------------------------------------------------

void test_out_high_while_the_uart_is_fresh_with_no_target_counts_as_a_target() {
  Fixture f;
  const PresenceInput input = {true, false, true};
  f.tracker.update(input, 100);
  TEST_ASSERT_TRUE(f.tracker.targetSeen());
  TEST_ASSERT_FALSE(f.tracker.degraded());
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Occupied),
                          static_cast<uint8_t>(f.tracker.state()));
}

void test_a_uart_target_with_out_low_counts_as_a_target() {
  Fixture f;
  const PresenceInput input = {true, true, false};
  f.tracker.update(input, 100);
  TEST_ASSERT_TRUE(f.tracker.targetSeen());
}

void test_a_stale_uart_report_with_a_target_is_ignored_when_out_is_low() {
  Fixture f;
  const PresenceInput input = {false, true, false};
  f.tracker.update(input, 100);
  TEST_ASSERT_FALSE(f.tracker.targetSeen());
  TEST_ASSERT_TRUE(f.tracker.degraded());
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Unknown),
                          static_cast<uint8_t>(f.tracker.state()));
  TEST_ASSERT_FALSE(f.tracker.everSawTarget());
}

void test_degraded_is_true_while_the_uart_is_stale_and_false_when_it_is_fresh_again() {
  Fixture f;
  f.tracker.update(kOutOnly, 100);
  TEST_ASSERT_TRUE(f.tracker.degraded());
  f.tracker.update(kUartTarget, 200);
  TEST_ASSERT_FALSE(f.tracker.degraded());
  f.tracker.update(kNothing, 300);
  TEST_ASSERT_TRUE(f.tracker.degraded());
  f.tracker.update(kUartNoTarget, 400);
  TEST_ASSERT_FALSE(f.tracker.degraded());
}

void test_out_pin_alone_keeps_the_room_occupied_while_the_uart_is_lost() {
  Fixture f;
  f.tracker.update(kUartTarget, 0);
  for (uint32_t i = 1; i <= 30; i++) f.tracker.update(kOutOnly, i * kMinute);
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Occupied),
                          static_cast<uint8_t>(f.tracker.state()));
  TEST_ASSERT_TRUE(f.tracker.degraded());
}

// --- Times -----------------------------------------------------------------------

void test_ms_until_empty_counts_down_in_unknown() {
  Fixture f(1000);
  TEST_ASSERT_EQUAL_UINT32(kTimeout, f.tracker.msUntilEmpty(1000));
  TEST_ASSERT_EQUAL_UINT32(kTimeout - 4000, f.tracker.msUntilEmpty(5000));
}

void test_ms_until_empty_counts_down_in_leaving_from_the_last_target() {
  Fixture f;
  f.tracker.update(kUartTarget, 1000);
  f.tracker.update(kUartNoTarget, 3000);
  TEST_ASSERT_EQUAL_UINT32(kTimeout - 4000, f.tracker.msUntilEmpty(5000));
  TEST_ASSERT_EQUAL_UINT32(1, f.tracker.msUntilEmpty(1000 + kTimeout - 1));
}

void test_ms_until_empty_is_zero_in_occupied_and_empty() {
  Fixture f;
  f.tracker.update(kUartTarget, 1000);
  TEST_ASSERT_EQUAL_UINT32(0, f.tracker.msUntilEmpty(2000));
  PresenceTracker other(kTimeout);
  other.begin(0);
  other.update(kUartNoTarget, kTimeout);
  TEST_ASSERT_EQUAL_UINT32(0, other.msUntilEmpty(kTimeout + 5));
}

void test_ms_until_empty_is_zero_when_the_time_is_up_but_not_yet_updated() {
  Fixture f(0);
  TEST_ASSERT_EQUAL_UINT32(0, f.tracker.msUntilEmpty(kTimeout));
  TEST_ASSERT_EQUAL_UINT32(0, f.tracker.msUntilEmpty(kTimeout + 12345));
}

void test_ms_since_target_counts_from_begin_when_no_target_was_seen() {
  Fixture f(2000);
  TEST_ASSERT_EQUAL_UINT32(0, f.tracker.msSinceTarget(2000));
  TEST_ASSERT_EQUAL_UINT32(8000, f.tracker.msSinceTarget(10000));
}

void test_ms_since_target_counts_from_the_last_update_with_a_target() {
  Fixture f;
  f.tracker.update(kUartTarget, 1000);
  f.tracker.update(kUartNoTarget, 4000);
  TEST_ASSERT_EQUAL_UINT32(9000, f.tracker.msSinceTarget(10000));
  f.tracker.update(kOutOnly, 12000);
  TEST_ASSERT_EQUAL_UINT32(500, f.tracker.msSinceTarget(12500));
}

void test_change_count_counts_every_state_change() {
  Fixture f;
  f.tracker.update(kUartTarget, 100);               // Unknown -> Occupied (1)
  f.tracker.update(kUartTarget, 200);               // no change
  f.tracker.update(kUartNoTarget, 300);             // Occupied -> Leaving (2)
  f.tracker.update(kUartNoTarget, 200 + kTimeout);  // Leaving -> Empty (3): timeout after the last target, at 200
  f.tracker.update(kUartTarget, 300 + kTimeout);    // Empty -> Occupied (4)
  TEST_ASSERT_EQUAL_UINT32(4, f.tracker.changeCount());
}

// --- Changing the timeout ---------------------------------------------------------

void test_a_shorter_timeout_while_leaving_gives_empty_at_the_next_update() {
  Fixture f;
  f.tracker.update(kUartTarget, 0);
  f.tracker.update(kUartNoTarget, 1000);
  TEST_ASSERT_FALSE(f.tracker.update(kUartNoTarget, 3 * kMinute));  // Leaving, 15 min timeout
  f.tracker.setEmptyTimeoutMs(2 * kMinute);                         // the running timer is 3 min old
  TEST_ASSERT_TRUE(f.tracker.update(kUartNoTarget, 3 * kMinute + 1));
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Empty),
                          static_cast<uint8_t>(f.tracker.state()));
}

void test_a_longer_timeout_while_empty_stays_empty() {
  Fixture f;
  f.tracker.update(kUartNoTarget, kTimeout);  // Empty
  f.tracker.setEmptyTimeoutMs(60 * kMinute);
  TEST_ASSERT_FALSE(f.tracker.update(kUartNoTarget, kTimeout + 1000));
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Empty),
                          static_cast<uint8_t>(f.tracker.state()));
}

void test_a_longer_timeout_while_leaving_lengthens_the_running_timer() {
  Fixture f;
  f.tracker.update(kUartTarget, 0);
  f.tracker.update(kUartNoTarget, 1000);
  f.tracker.setEmptyTimeoutMs(30 * kMinute);
  TEST_ASSERT_FALSE(f.tracker.update(kUartNoTarget, kTimeout));
  TEST_ASSERT_EQUAL_UINT32(15 * kMinute, f.tracker.msUntilEmpty(kTimeout));
  TEST_ASSERT_TRUE(f.tracker.update(kUartNoTarget, 30 * kMinute));
}

void test_a_timeout_of_zero_gives_the_minimum_of_1000_ms() {
  Fixture f;
  f.tracker.setEmptyTimeoutMs(0);
  TEST_ASSERT_EQUAL_UINT32(1000, f.tracker.emptyTimeoutMs());
  f.tracker.setEmptyTimeoutMs(999);
  TEST_ASSERT_EQUAL_UINT32(1000, f.tracker.emptyTimeoutMs());
  f.tracker.setEmptyTimeoutMs(1000);
  TEST_ASSERT_EQUAL_UINT32(1000, f.tracker.emptyTimeoutMs());
  f.tracker.setEmptyTimeoutMs(1001);
  TEST_ASSERT_EQUAL_UINT32(1001, f.tracker.emptyTimeoutMs());
}

void test_the_constructor_also_applies_the_minimum_timeout() {
  PresenceTracker tracker(0);
  TEST_ASSERT_EQUAL_UINT32(1000, tracker.emptyTimeoutMs());
}

void test_the_timeout_takes_effect_at_the_next_update_not_before() {
  Fixture f;
  f.tracker.update(kUartTarget, 0);
  f.tracker.update(kUartNoTarget, 1000);
  f.tracker.setEmptyTimeoutMs(1000);
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Leaving),
                          static_cast<uint8_t>(f.tracker.state()));
}

// --- The millis() wrap -------------------------------------------------------------

void test_unknown_becomes_empty_across_the_millis_wrap() {
  Fixture f(0xFFFFF000u);
  // 0xFFFFF000 + 15 minutes wraps to a small number.
  const uint32_t due = 0xFFFFF000u + kTimeout;
  TEST_ASSERT_TRUE(due < 0xFFFFF000u);  // it did wrap
  TEST_ASSERT_FALSE(f.tracker.update(kUartNoTarget, due - 1));
  TEST_ASSERT_TRUE(f.tracker.update(kUartNoTarget, due));
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Empty),
                          static_cast<uint8_t>(f.tracker.state()));
}

void test_unknown_becomes_occupied_after_the_millis_wrap() {
  Fixture f(0xFFFFF000u);
  TEST_ASSERT_TRUE(f.tracker.update(kUartTarget, 0x00000500u));
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Occupied),
                          static_cast<uint8_t>(f.tracker.state()));
}

void test_leaving_becomes_empty_across_the_millis_wrap() {
  Fixture f(0xFFFFF000u);
  f.tracker.update(kUartTarget, 0xFFFFF800u);   // the last target, before the wrap
  f.tracker.update(kUartNoTarget, 0x00000100u); // after the wrap: Leaving
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Leaving),
                          static_cast<uint8_t>(f.tracker.state()));
  const uint32_t due = 0xFFFFF800u + kTimeout;
  TEST_ASSERT_FALSE(f.tracker.update(kUartNoTarget, due - 1));
  TEST_ASSERT_TRUE(f.tracker.update(kUartNoTarget, due));
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Empty),
                          static_cast<uint8_t>(f.tracker.state()));
}

void test_leaving_becomes_occupied_and_empty_becomes_occupied_across_the_millis_wrap() {
  Fixture f(0xFFFFF000u);
  f.tracker.update(kUartTarget, 0xFFFFFF00u);
  f.tracker.update(kUartNoTarget, 0xFFFFFF80u);
  TEST_ASSERT_TRUE(f.tracker.update(kUartTarget, 0x00000200u));  // Leaving -> Occupied
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Occupied),
                          static_cast<uint8_t>(f.tracker.state()));
  f.tracker.update(kUartNoTarget, 0x00000300u);
  f.tracker.update(kUartNoTarget, 0x00000200u + kTimeout);       // Empty
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(PresenceState::Empty),
                          static_cast<uint8_t>(f.tracker.state()));
  TEST_ASSERT_TRUE(f.tracker.update(kUartTarget, 0x00000200u + kTimeout + 50));
}

void test_times_are_right_across_the_millis_wrap() {
  Fixture f(0xFFFFF000u);
  TEST_ASSERT_EQUAL_UINT32(kTimeout - 0x1000u - 0x10u, f.tracker.msUntilEmpty(0x10u));
  TEST_ASSERT_EQUAL_UINT32(0x1000u + 0x10u, f.tracker.msSinceTarget(0x10u));
  f.tracker.update(kUartTarget, 0xFFFFFFF0u);
  TEST_ASSERT_EQUAL_UINT32(0x20u, f.tracker.msSinceTarget(0x10u));
}

// --- Text --------------------------------------------------------------------------

void test_the_text_of_each_state_is_the_word_of_schema_md() {
  TEST_ASSERT_EQUAL_STRING("unknown", presenceStateText(PresenceState::Unknown));
  TEST_ASSERT_EQUAL_STRING("occupied", presenceStateText(PresenceState::Occupied));
  TEST_ASSERT_EQUAL_STRING("leaving", presenceStateText(PresenceState::Leaving));
  TEST_ASSERT_EQUAL_STRING("empty", presenceStateText(PresenceState::Empty));
}

void test_an_invalid_state_value_has_the_text_question_mark() {
  TEST_ASSERT_EQUAL_STRING("?", presenceStateText(static_cast<PresenceState>(4)));
  TEST_ASSERT_EQUAL_STRING("?", presenceStateText(static_cast<PresenceState>(255)));
}

void test_the_numeric_values_of_the_states_are_fixed() {
  // The screen library takes these numbers without including this library.
  TEST_ASSERT_EQUAL_UINT8(0, static_cast<uint8_t>(PresenceState::Unknown));
  TEST_ASSERT_EQUAL_UINT8(1, static_cast<uint8_t>(PresenceState::Occupied));
  TEST_ASSERT_EQUAL_UINT8(2, static_cast<uint8_t>(PresenceState::Leaving));
  TEST_ASSERT_EQUAL_UINT8(3, static_cast<uint8_t>(PresenceState::Empty));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_a_new_tracker_starts_unknown);
  RUN_TEST(test_a_new_tracker_has_never_seen_a_target_and_has_no_changes);
  RUN_TEST(test_the_default_timeout_given_to_the_constructor_is_kept);
  RUN_TEST(test_unknown_becomes_occupied_on_a_uart_target);
  RUN_TEST(test_unknown_becomes_occupied_on_out_high_while_the_uart_is_stale);
  RUN_TEST(test_unknown_stays_unknown_one_millisecond_before_the_timeout);
  RUN_TEST(test_unknown_becomes_empty_at_exactly_the_timeout_since_begin);
  RUN_TEST(test_unknown_with_only_stale_data_and_out_low_still_becomes_empty_after_the_timeout);
  RUN_TEST(test_occupied_becomes_leaving_on_the_first_update_without_a_target);
  RUN_TEST(test_update_returns_true_once_and_false_for_the_same_state_after_that);
  RUN_TEST(test_leaving_becomes_occupied_when_the_target_returns);
  RUN_TEST(test_leaving_stays_leaving_one_millisecond_before_the_timeout_after_the_last_target);
  RUN_TEST(test_leaving_becomes_empty_at_exactly_the_timeout_after_the_last_target);
  RUN_TEST(test_a_still_sleeper_who_vanishes_for_5_minutes_again_and_again_is_never_empty);
  RUN_TEST(test_a_target_that_returns_restarts_the_timeout);
  RUN_TEST(test_empty_becomes_occupied_on_one_target_update);
  RUN_TEST(test_empty_never_goes_back_to_leaving);
  RUN_TEST(test_out_high_while_the_uart_is_fresh_with_no_target_counts_as_a_target);
  RUN_TEST(test_a_uart_target_with_out_low_counts_as_a_target);
  RUN_TEST(test_a_stale_uart_report_with_a_target_is_ignored_when_out_is_low);
  RUN_TEST(test_degraded_is_true_while_the_uart_is_stale_and_false_when_it_is_fresh_again);
  RUN_TEST(test_out_pin_alone_keeps_the_room_occupied_while_the_uart_is_lost);
  RUN_TEST(test_ms_until_empty_counts_down_in_unknown);
  RUN_TEST(test_ms_until_empty_counts_down_in_leaving_from_the_last_target);
  RUN_TEST(test_ms_until_empty_is_zero_in_occupied_and_empty);
  RUN_TEST(test_ms_until_empty_is_zero_when_the_time_is_up_but_not_yet_updated);
  RUN_TEST(test_ms_since_target_counts_from_begin_when_no_target_was_seen);
  RUN_TEST(test_ms_since_target_counts_from_the_last_update_with_a_target);
  RUN_TEST(test_change_count_counts_every_state_change);
  RUN_TEST(test_a_shorter_timeout_while_leaving_gives_empty_at_the_next_update);
  RUN_TEST(test_a_longer_timeout_while_empty_stays_empty);
  RUN_TEST(test_a_longer_timeout_while_leaving_lengthens_the_running_timer);
  RUN_TEST(test_a_timeout_of_zero_gives_the_minimum_of_1000_ms);
  RUN_TEST(test_the_constructor_also_applies_the_minimum_timeout);
  RUN_TEST(test_the_timeout_takes_effect_at_the_next_update_not_before);
  RUN_TEST(test_unknown_becomes_empty_across_the_millis_wrap);
  RUN_TEST(test_unknown_becomes_occupied_after_the_millis_wrap);
  RUN_TEST(test_leaving_becomes_empty_across_the_millis_wrap);
  RUN_TEST(test_leaving_becomes_occupied_and_empty_becomes_occupied_across_the_millis_wrap);
  RUN_TEST(test_times_are_right_across_the_millis_wrap);
  RUN_TEST(test_the_text_of_each_state_is_the_word_of_schema_md);
  RUN_TEST(test_an_invalid_state_value_has_the_text_question_mark);
  RUN_TEST(test_the_numeric_values_of_the_states_are_fixed);
  return UNITY_END();
}
