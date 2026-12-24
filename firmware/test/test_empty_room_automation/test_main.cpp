// Unit tests of the empty-room automation (lib/aura_ac/empty_room_automation).
// Run on the computer: pio test -e native
//
// The automation only says when it WANTS to ask the gate for an OFF. It sends
// nothing. The tests play the application's loop: tell it every presence change,
// ask wantsOff(), and report the gate's verdict.

#include <stddef.h>
#include <stdint.h>

#include <unity.h>

#include "ac_types.h"
#include "empty_room_automation.h"
#include "presence.h"
#include "safety_gate.h"

// Unity looks for these two by their C names.
extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

// Every verdict that is not "too fast": each one uses up the attempt.
const GateVerdict kVerdictsThatCount[] = {
    GateVerdict::Send,
    GateVerdict::RefusedNoCode,
    GateVerdict::RefusedCompressorRest,
    GateVerdict::RefusedAutomationOn,
    GateVerdict::RefusedBootGrace,
    GateVerdict::RefusedPresenceUnknown,
    GateVerdict::RefusedPresenceDegraded,
    GateVerdict::RefusedRadarError,
    GateVerdict::RefusedOffCodeNotReal,
};

// The room becomes empty: what the application does on a presence change.
void roomBecomesEmpty(EmptyRoomAutomation &automation) {
  automation.presenceChanged(PresenceState::Empty);
}

}  // namespace

// --- Enabled -----------------------------------------------------------------

void test_it_is_enabled_by_default() {
  EmptyRoomAutomation automation;
  TEST_ASSERT_TRUE(automation.enabled());
}

void test_set_enabled_turns_it_off_and_on() {
  EmptyRoomAutomation automation;
  automation.setEnabled(false);
  TEST_ASSERT_FALSE(automation.enabled());
  automation.setEnabled(true);
  TEST_ASSERT_TRUE(automation.enabled());
}

// --- When it wants an OFF ------------------------------------------------------

void test_it_wants_off_when_the_room_is_empty_and_the_ac_is_known_on() {
  EmptyRoomAutomation automation;
  roomBecomesEmpty(automation);
  TEST_ASSERT_TRUE(automation.wantsOff(PresenceState::Empty, AcPowerState::On));
}

void test_it_wants_off_when_the_room_is_empty_and_the_ac_state_is_unknown() {
  EmptyRoomAutomation automation;
  roomBecomesEmpty(automation);
  TEST_ASSERT_TRUE(automation.wantsOff(PresenceState::Empty, AcPowerState::Unknown));
}

void test_it_does_not_want_off_when_the_ac_is_known_off() {
  EmptyRoomAutomation automation;
  roomBecomesEmpty(automation);
  TEST_ASSERT_FALSE(automation.wantsOff(PresenceState::Empty, AcPowerState::Off));
}

void test_it_does_not_want_off_unless_the_room_is_empty() {
  EmptyRoomAutomation automation;
  TEST_ASSERT_FALSE(automation.wantsOff(PresenceState::Unknown, AcPowerState::On));
  TEST_ASSERT_FALSE(automation.wantsOff(PresenceState::Occupied, AcPowerState::On));
  TEST_ASSERT_FALSE(automation.wantsOff(PresenceState::Leaving, AcPowerState::On));
}

void test_it_does_not_want_off_when_disabled() {
  EmptyRoomAutomation automation;
  roomBecomesEmpty(automation);
  automation.setEnabled(false);
  TEST_ASSERT_FALSE(automation.wantsOff(PresenceState::Empty, AcPowerState::On));
}

void test_enabling_it_again_in_an_empty_room_makes_it_want_off() {
  EmptyRoomAutomation automation;
  roomBecomesEmpty(automation);
  automation.setEnabled(false);
  automation.setEnabled(true);
  TEST_ASSERT_TRUE(automation.wantsOff(PresenceState::Empty, AcPowerState::On));
}

// --- At most one attempt per empty period (SR-03) ------------------------------

void test_after_an_attempt_it_does_not_ask_again_whatever_the_verdict() {
  for (const GateVerdict verdict : kVerdictsThatCount) {
    EmptyRoomAutomation automation;
    roomBecomesEmpty(automation);
    TEST_ASSERT_TRUE(automation.wantsOff(PresenceState::Empty, AcPowerState::On));
    automation.recordAttempt(verdict, 1000);
    TEST_ASSERT_FALSE_MESSAGE(automation.wantsOff(PresenceState::Empty, AcPowerState::On),
                              gateVerdictText(verdict));
    TEST_ASSERT_FALSE_MESSAGE(automation.wantsOff(PresenceState::Empty, AcPowerState::Unknown),
                              gateVerdictText(verdict));
  }
}

void test_too_fast_does_not_use_up_the_attempt() {
  EmptyRoomAutomation automation;
  roomBecomesEmpty(automation);
  automation.recordAttempt(GateVerdict::RefusedTooFast, 1000);
  TEST_ASSERT_TRUE(automation.wantsOff(PresenceState::Empty, AcPowerState::On));
  automation.recordAttempt(GateVerdict::RefusedTooFast, 1500);
  TEST_ASSERT_TRUE(automation.wantsOff(PresenceState::Empty, AcPowerState::On));
}

void test_an_attempt_after_too_fast_uses_up_the_period() {
  EmptyRoomAutomation automation;
  roomBecomesEmpty(automation);
  automation.recordAttempt(GateVerdict::RefusedTooFast, 1000);
  automation.recordAttempt(GateVerdict::Send, 3000);
  TEST_ASSERT_FALSE(automation.wantsOff(PresenceState::Empty, AcPowerState::On));
}

void test_a_new_empty_period_allows_a_new_attempt() {
  EmptyRoomAutomation automation;
  roomBecomesEmpty(automation);
  automation.recordAttempt(GateVerdict::RefusedBootGrace, 1000);
  TEST_ASSERT_FALSE(automation.wantsOff(PresenceState::Empty, AcPowerState::On));

  automation.presenceChanged(PresenceState::Occupied);  // someone comes back
  TEST_ASSERT_FALSE(automation.wantsOff(PresenceState::Occupied, AcPowerState::On));
  automation.presenceChanged(PresenceState::Leaving);
  roomBecomesEmpty(automation);                         // and leaves again
  TEST_ASSERT_TRUE(automation.wantsOff(PresenceState::Empty, AcPowerState::On));
}

void test_each_new_empty_period_gets_exactly_one_attempt() {
  EmptyRoomAutomation automation;
  for (int period = 0; period < 3; period++) {
    roomBecomesEmpty(automation);
    TEST_ASSERT_TRUE(automation.wantsOff(PresenceState::Empty, AcPowerState::On));
    automation.recordAttempt(GateVerdict::Send, 1000);
    TEST_ASSERT_FALSE(automation.wantsOff(PresenceState::Empty, AcPowerState::On));
    automation.presenceChanged(PresenceState::Occupied);
  }
}

void test_being_told_about_the_same_empty_state_twice_does_not_start_a_new_period() {
  EmptyRoomAutomation automation;
  roomBecomesEmpty(automation);
  automation.recordAttempt(GateVerdict::Send, 1000);
  roomBecomesEmpty(automation);
  TEST_ASSERT_FALSE(automation.wantsOff(PresenceState::Empty, AcPowerState::On));
}

void test_leaving_and_occupied_do_not_use_up_or_give_back_anything_before_the_first_empty() {
  EmptyRoomAutomation automation;
  automation.presenceChanged(PresenceState::Occupied);
  automation.presenceChanged(PresenceState::Leaving);
  roomBecomesEmpty(automation);
  TEST_ASSERT_TRUE(automation.wantsOff(PresenceState::Empty, AcPowerState::On));
}

// --- Respect the person: an AC turned on by the remote -------------------------

void test_an_ac_turned_on_by_the_remote_after_the_attempt_is_not_turned_off_again() {
  EmptyRoomAutomation automation;
  roomBecomesEmpty(automation);
  automation.observePower(AcPowerState::On);
  automation.recordAttempt(GateVerdict::Send, 1000);  // the AC went off
  automation.observePower(AcPowerState::Off);
  TEST_ASSERT_FALSE(automation.wantsOff(PresenceState::Empty, AcPowerState::Off));
  // A person turns it on with the original remote, the room still reads empty.
  automation.observePower(AcPowerState::On);
  TEST_ASSERT_FALSE(automation.wantsOff(PresenceState::Empty, AcPowerState::On));
}

void test_an_ac_that_was_already_off_when_the_room_became_empty_is_not_turned_off_after_the_remote_turns_it_on() {
  EmptyRoomAutomation automation;
  automation.observePower(AcPowerState::Off);
  roomBecomesEmpty(automation);
  automation.observePower(AcPowerState::Off);
  TEST_ASSERT_FALSE(automation.wantsOff(PresenceState::Empty, AcPowerState::Off));  // no attempt used
  // The remote turns it on while the room still reads empty.
  automation.observePower(AcPowerState::On);
  TEST_ASSERT_FALSE(automation.wantsOff(PresenceState::Empty, AcPowerState::On));
}

void test_the_off_seen_in_one_empty_period_does_not_carry_over_to_the_next() {
  EmptyRoomAutomation automation;
  roomBecomesEmpty(automation);
  automation.observePower(AcPowerState::Off);
  automation.presenceChanged(PresenceState::Occupied);
  // The person turned the AC on while in the room, then left again.
  automation.observePower(AcPowerState::On);
  roomBecomesEmpty(automation);
  automation.observePower(AcPowerState::On);
  TEST_ASSERT_TRUE(automation.wantsOff(PresenceState::Empty, AcPowerState::On));
}

void test_an_off_seen_while_the_room_is_not_empty_does_not_block_the_next_empty_period() {
  EmptyRoomAutomation automation;
  automation.presenceChanged(PresenceState::Occupied);
  automation.observePower(AcPowerState::Off);
  automation.observePower(AcPowerState::On);  // turned on in the room
  roomBecomesEmpty(automation);
  automation.observePower(AcPowerState::On);
  TEST_ASSERT_TRUE(automation.wantsOff(PresenceState::Empty, AcPowerState::On));
}

void test_an_unknown_power_never_counts_as_seen_off() {
  EmptyRoomAutomation automation;
  roomBecomesEmpty(automation);
  automation.observePower(AcPowerState::Unknown);
  TEST_ASSERT_TRUE(automation.wantsOff(PresenceState::Empty, AcPowerState::Unknown));
}

// --- What it remembers for the status -----------------------------------------

void test_before_any_attempt_there_is_nothing_to_report() {
  const EmptyRoomAutomation automation;
  TEST_ASSERT_FALSE(automation.hasAttempt());
  TEST_ASSERT_EQUAL_UINT32(0, automation.attemptCount());
}

void test_the_last_attempt_is_remembered() {
  EmptyRoomAutomation automation;
  roomBecomesEmpty(automation);
  automation.recordAttempt(GateVerdict::RefusedRadarError, 4242);
  TEST_ASSERT_TRUE(automation.hasAttempt());
  TEST_ASSERT_TRUE(automation.lastVerdict() == GateVerdict::RefusedRadarError);
  TEST_ASSERT_EQUAL_UINT32(4242, automation.lastAttemptMs());
  TEST_ASSERT_EQUAL_UINT32(1, automation.attemptCount());
}

void test_every_recorded_attempt_is_counted_and_the_latest_wins() {
  EmptyRoomAutomation automation;
  roomBecomesEmpty(automation);
  automation.recordAttempt(GateVerdict::RefusedTooFast, 100);
  automation.recordAttempt(GateVerdict::Send, UINT32_MAX);
  TEST_ASSERT_EQUAL_UINT32(2, automation.attemptCount());
  TEST_ASSERT_TRUE(automation.lastVerdict() == GateVerdict::Send);
  TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, automation.lastAttemptMs());
}

void test_the_report_survives_a_new_empty_period() {
  EmptyRoomAutomation automation;
  roomBecomesEmpty(automation);
  automation.recordAttempt(GateVerdict::Send, 100);
  automation.presenceChanged(PresenceState::Occupied);
  TEST_ASSERT_TRUE(automation.hasAttempt());
  TEST_ASSERT_TRUE(automation.lastVerdict() == GateVerdict::Send);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_it_is_enabled_by_default);
  RUN_TEST(test_set_enabled_turns_it_off_and_on);
  RUN_TEST(test_it_wants_off_when_the_room_is_empty_and_the_ac_is_known_on);
  RUN_TEST(test_it_wants_off_when_the_room_is_empty_and_the_ac_state_is_unknown);
  RUN_TEST(test_it_does_not_want_off_when_the_ac_is_known_off);
  RUN_TEST(test_it_does_not_want_off_unless_the_room_is_empty);
  RUN_TEST(test_it_does_not_want_off_when_disabled);
  RUN_TEST(test_enabling_it_again_in_an_empty_room_makes_it_want_off);
  RUN_TEST(test_after_an_attempt_it_does_not_ask_again_whatever_the_verdict);
  RUN_TEST(test_too_fast_does_not_use_up_the_attempt);
  RUN_TEST(test_an_attempt_after_too_fast_uses_up_the_period);
  RUN_TEST(test_a_new_empty_period_allows_a_new_attempt);
  RUN_TEST(test_each_new_empty_period_gets_exactly_one_attempt);
  RUN_TEST(test_being_told_about_the_same_empty_state_twice_does_not_start_a_new_period);
  RUN_TEST(test_leaving_and_occupied_do_not_use_up_or_give_back_anything_before_the_first_empty);
  RUN_TEST(test_an_ac_turned_on_by_the_remote_after_the_attempt_is_not_turned_off_again);
  RUN_TEST(test_an_ac_that_was_already_off_when_the_room_became_empty_is_not_turned_off_after_the_remote_turns_it_on);
  RUN_TEST(test_the_off_seen_in_one_empty_period_does_not_carry_over_to_the_next);
  RUN_TEST(test_an_off_seen_while_the_room_is_not_empty_does_not_block_the_next_empty_period);
  RUN_TEST(test_an_unknown_power_never_counts_as_seen_off);
  RUN_TEST(test_before_any_attempt_there_is_nothing_to_report);
  RUN_TEST(test_the_last_attempt_is_remembered);
  RUN_TEST(test_every_recorded_attempt_is_counted_and_the_latest_wins);
  RUN_TEST(test_the_report_survives_a_new_empty_period);
  return UNITY_END();
}
