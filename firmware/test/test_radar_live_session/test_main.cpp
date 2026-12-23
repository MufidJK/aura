// Unit tests of the live radar session (lib/aura_net/radar_live_session). Run on the
// computer: pio test -e native
//
// SCHEMA.md v0.3 section 4.1, `radar_live`: 60 seconds of live radar data from each
// command, one message per second, and no stop command: without a renewal the session
// ends by itself. The class gets the time as an argument, so no test has to wait.

#include <stdint.h>

#include <unity.h>

#include "net_config.h"
#include "radar_live_session.h"

extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

// Calls the session as loop() does, every stepMs for lengthMs from fromMs, and counts
// the messages.
uint32_t countMessages(RadarLiveSession &session, uint32_t fromMs, uint32_t lengthMs,
                       uint32_t stepMs) {
  uint32_t messages = 0;
  for (uint32_t elapsed = 0; elapsed < lengthMs; elapsed += stepMs) {
    session.update(fromMs + elapsed);
    if (session.takeMessageDue(fromMs + elapsed)) messages++;
  }
  return messages;
}

}  // namespace

// --- Start and end ----------------------------------------------------------------

void test_the_session_is_60_seconds_with_a_message_every_second() {
  TEST_ASSERT_EQUAL_UINT32(60000, kRadarLiveSessionMs);
  TEST_ASSERT_EQUAL_UINT32(1000, kRadarLiveIntervalMs);
}

void test_nothing_runs_before_the_first_request() {
  RadarLiveSession session;
  TEST_ASSERT_FALSE(session.running(0));
  TEST_ASSERT_FALSE(session.running(123456));
  TEST_ASSERT_FALSE(session.takeMessageDue(0));
  TEST_ASSERT_FALSE(session.takeMessageDue(123456));
  TEST_ASSERT_FALSE(session.update(123456));
  TEST_ASSERT_EQUAL_UINT32(0, session.secondsLeft(0));
}

void test_a_request_starts_the_session() {
  RadarLiveSession session;
  TEST_ASSERT_TRUE(session.request(5000));
  TEST_ASSERT_TRUE(session.running(5000));
  TEST_ASSERT_FALSE(session.update(5000));
}

void test_the_session_ends_at_exactly_60_seconds() {
  RadarLiveSession session;
  session.request(5000);
  TEST_ASSERT_TRUE(session.running(64999));
  TEST_ASSERT_FALSE(session.update(64999));
  TEST_ASSERT_FALSE(session.running(65000));  // also before update() has seen the end
  TEST_ASSERT_FALSE(session.takeMessageDue(65000));
  TEST_ASSERT_TRUE(session.update(65000));
  TEST_ASSERT_FALSE(session.running(65000));
}

void test_the_end_is_reported_once() {
  RadarLiveSession session;
  session.request(0);
  TEST_ASSERT_TRUE(session.update(60010));
  TEST_ASSERT_FALSE(session.update(60010));
  TEST_ASSERT_FALSE(session.update(60020));
}

void test_asking_if_it_runs_does_not_use_up_the_report_of_the_end() {
  RadarLiveSession session;
  session.request(0);
  TEST_ASSERT_FALSE(session.running(60000));
  TEST_ASSERT_FALSE(session.takeMessageDue(60000));
  TEST_ASSERT_EQUAL_UINT32(0, session.secondsLeft(60000));
  TEST_ASSERT_TRUE(session.update(60000));
}

// --- Renewal ------------------------------------------------------------------------

void test_a_renewal_is_not_a_start_and_gives_60_seconds_from_the_renewal() {
  RadarLiveSession session;
  TEST_ASSERT_TRUE(session.request(0));
  TEST_ASSERT_FALSE(session.request(45000));
  TEST_ASSERT_FALSE(session.update(60000));
  TEST_ASSERT_TRUE(session.running(60000));
  TEST_ASSERT_TRUE(session.running(104999));
  TEST_ASSERT_FALSE(session.running(105000));
  TEST_ASSERT_TRUE(session.update(105000));
}

void test_a_renewal_in_the_last_millisecond_still_counts() {
  RadarLiveSession session;
  session.request(0);
  TEST_ASSERT_FALSE(session.request(59999));
  TEST_ASSERT_TRUE(session.running(119998));
  TEST_ASSERT_FALSE(session.running(119999));
}

void test_a_renewal_sends_no_extra_message_and_does_not_move_the_grid() {
  RadarLiveSession session;
  session.request(0);
  TEST_ASSERT_TRUE(session.takeMessageDue(0));
  TEST_ASSERT_TRUE(session.takeMessageDue(1000));
  session.request(1400);
  TEST_ASSERT_FALSE(session.takeMessageDue(1400));
  TEST_ASSERT_FALSE(session.takeMessageDue(1999));
  TEST_ASSERT_TRUE(session.takeMessageDue(2000));
  TEST_ASSERT_FALSE(session.takeMessageDue(2400));
  TEST_ASSERT_TRUE(session.takeMessageDue(3000));
}

void test_a_renewal_before_the_first_message_gives_one_message() {
  RadarLiveSession session;
  session.request(0);
  session.request(10);
  TEST_ASSERT_TRUE(session.takeMessageDue(20));
  TEST_ASSERT_FALSE(session.takeMessageDue(30));
}

// --- Message timing -----------------------------------------------------------------

void test_a_message_is_due_at_once_and_then_every_second() {
  RadarLiveSession session;
  session.request(7000);
  TEST_ASSERT_TRUE(session.takeMessageDue(7000));
  TEST_ASSERT_FALSE(session.takeMessageDue(7000));  // marked as sent
  TEST_ASSERT_FALSE(session.takeMessageDue(7999));
  TEST_ASSERT_TRUE(session.takeMessageDue(8000));
  TEST_ASSERT_FALSE(session.takeMessageDue(8001));
  TEST_ASSERT_TRUE(session.takeMessageDue(9000));
}

void test_a_session_gives_60_messages() {
  RadarLiveSession session;
  session.request(0);
  TEST_ASSERT_EQUAL_UINT32(60, countMessages(session, 0, 70000, 10));
}

void test_a_session_gives_60_messages_when_the_loop_does_not_hit_the_grid() {
  RadarLiveSession session;
  session.request(0);
  // 7 ms does not divide 1000: nearly every message is a little late.
  TEST_ASSERT_EQUAL_UINT32(60, countMessages(session, 0, 70000, 7));
}

void test_a_late_loop_pass_does_not_move_the_grid() {
  RadarLiveSession session;
  session.request(0);
  TEST_ASSERT_TRUE(session.takeMessageDue(0));
  TEST_ASSERT_TRUE(session.takeMessageDue(1100));
  TEST_ASSERT_FALSE(session.takeMessageDue(1999));
  TEST_ASSERT_TRUE(session.takeMessageDue(2000));
}

void test_a_late_first_message_does_not_move_the_grid() {
  RadarLiveSession session;
  session.request(0);
  TEST_ASSERT_TRUE(session.takeMessageDue(300));
  TEST_ASSERT_FALSE(session.takeMessageDue(999));
  TEST_ASSERT_TRUE(session.takeMessageDue(1000));
}

void test_a_long_gap_gives_one_message_and_not_a_burst() {
  RadarLiveSession session;
  session.request(0);
  TEST_ASSERT_TRUE(session.takeMessageDue(0));
  TEST_ASSERT_TRUE(session.takeMessageDue(5300));
  TEST_ASSERT_FALSE(session.takeMessageDue(5300));
  TEST_ASSERT_FALSE(session.takeMessageDue(5999));
  TEST_ASSERT_TRUE(session.takeMessageDue(6000));
}

// --- The millis() wrap ----------------------------------------------------------------

void test_the_session_runs_through_a_millis_wrap() {
  RadarLiveSession session;
  const uint32_t start = 0u - 30500u;  // 30.5 s before millis() goes back to 0
  TEST_ASSERT_TRUE(session.request(start));
  TEST_ASSERT_TRUE(session.running(0));
  TEST_ASSERT_EQUAL_UINT32(30, session.secondsLeft(0));  // 29.5 s, rounded up
  TEST_ASSERT_FALSE(session.request(0));                 // a renewal, not a start
  TEST_ASSERT_TRUE(session.running(59999));
  TEST_ASSERT_FALSE(session.running(60000));
  TEST_ASSERT_TRUE(session.update(60000));
}

void test_a_session_across_the_wrap_gives_60_messages() {
  RadarLiveSession session;
  const uint32_t start = 0u - 30500u;
  session.request(start);
  TEST_ASSERT_EQUAL_UINT32(60, countMessages(session, start, 70000, 10));
}

void test_an_ended_session_stays_ended_when_millis_comes_round() {
  RadarLiveSession session;
  session.request(5000);
  TEST_ASSERT_TRUE(session.takeMessageDue(5000));
  TEST_ASSERT_TRUE(session.update(65000));
  // 49.7 days later millis() has the values of the session again.
  const uint32_t times[] = {4999, 5000, 5001, 6000, 64999, 65000};
  for (const uint32_t now : times) {
    TEST_ASSERT_FALSE(session.running(now));
    TEST_ASSERT_FALSE(session.takeMessageDue(now));
    TEST_ASSERT_FALSE(session.update(now));
    TEST_ASSERT_EQUAL_UINT32(0, session.secondsLeft(now));
  }
}

// --- Restart --------------------------------------------------------------------------

void test_a_request_after_the_end_is_a_start_with_an_immediate_message() {
  RadarLiveSession session;
  session.request(0);
  TEST_ASSERT_TRUE(session.takeMessageDue(59000));
  TEST_ASSERT_TRUE(session.update(60000));
  TEST_ASSERT_TRUE(session.request(60300));
  TEST_ASSERT_TRUE(session.takeMessageDue(60300));
  TEST_ASSERT_FALSE(session.takeMessageDue(61299));  // a new grid, from the new start
  TEST_ASSERT_TRUE(session.takeMessageDue(61300));
  TEST_ASSERT_TRUE(session.running(120299));
  TEST_ASSERT_FALSE(session.running(120300));
}

void test_a_request_after_the_end_is_a_start_even_without_an_update_in_between() {
  RadarLiveSession session;
  session.request(0);
  TEST_ASSERT_TRUE(session.takeMessageDue(59900));
  TEST_ASSERT_TRUE(session.request(60000));
  TEST_ASSERT_TRUE(session.takeMessageDue(60000));
  TEST_ASSERT_FALSE(session.update(60000));  // the new session is running
  TEST_ASSERT_TRUE(session.running(60000));
}

// --- Seconds left -----------------------------------------------------------------------

void test_seconds_left_is_rounded_up_and_0_when_not_running() {
  RadarLiveSession session;
  session.request(0);
  TEST_ASSERT_EQUAL_UINT32(60, session.secondsLeft(0));
  TEST_ASSERT_EQUAL_UINT32(60, session.secondsLeft(1));
  TEST_ASSERT_EQUAL_UINT32(60, session.secondsLeft(999));
  TEST_ASSERT_EQUAL_UINT32(59, session.secondsLeft(1000));
  TEST_ASSERT_EQUAL_UINT32(1, session.secondsLeft(59000));
  TEST_ASSERT_EQUAL_UINT32(1, session.secondsLeft(59999));
  TEST_ASSERT_EQUAL_UINT32(0, session.secondsLeft(60000));
}

void test_seconds_left_starts_again_at_a_renewal() {
  RadarLiveSession session;
  session.request(0);
  session.request(45000);
  TEST_ASSERT_EQUAL_UINT32(60, session.secondsLeft(45000));
  TEST_ASSERT_EQUAL_UINT32(45, session.secondsLeft(60000));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_the_session_is_60_seconds_with_a_message_every_second);
  RUN_TEST(test_nothing_runs_before_the_first_request);
  RUN_TEST(test_a_request_starts_the_session);
  RUN_TEST(test_the_session_ends_at_exactly_60_seconds);
  RUN_TEST(test_the_end_is_reported_once);
  RUN_TEST(test_asking_if_it_runs_does_not_use_up_the_report_of_the_end);
  RUN_TEST(test_a_renewal_is_not_a_start_and_gives_60_seconds_from_the_renewal);
  RUN_TEST(test_a_renewal_in_the_last_millisecond_still_counts);
  RUN_TEST(test_a_renewal_sends_no_extra_message_and_does_not_move_the_grid);
  RUN_TEST(test_a_renewal_before_the_first_message_gives_one_message);
  RUN_TEST(test_a_message_is_due_at_once_and_then_every_second);
  RUN_TEST(test_a_session_gives_60_messages);
  RUN_TEST(test_a_session_gives_60_messages_when_the_loop_does_not_hit_the_grid);
  RUN_TEST(test_a_late_loop_pass_does_not_move_the_grid);
  RUN_TEST(test_a_late_first_message_does_not_move_the_grid);
  RUN_TEST(test_a_long_gap_gives_one_message_and_not_a_burst);
  RUN_TEST(test_the_session_runs_through_a_millis_wrap);
  RUN_TEST(test_a_session_across_the_wrap_gives_60_messages);
  RUN_TEST(test_an_ended_session_stays_ended_when_millis_comes_round);
  RUN_TEST(test_a_request_after_the_end_is_a_start_with_an_immediate_message);
  RUN_TEST(test_a_request_after_the_end_is_a_start_even_without_an_update_in_between);
  RUN_TEST(test_seconds_left_is_rounded_up_and_0_when_not_running);
  RUN_TEST(test_seconds_left_starts_again_at_a_renewal);
  return UNITY_END();
}
