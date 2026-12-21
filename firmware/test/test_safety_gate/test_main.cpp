// Unit tests of the AC types, the safety gate, and the checks of a learned code
// (lib/aura_ac/). Run on the computer: pio test -e native
//
// The gate decides, it never sends. Every test builds a gate, feeds it events with
// a time in milliseconds, and checks the verdict. Several tests cross the 32-bit
// millis() wrap on purpose.

#include <stddef.h>
#include <stdint.h>

#include <unity.h>

#include "ac_code_check.h"
#include "ac_types.h"
#include "safety_gate.h"

// Unity looks for these two by their C names.
extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

constexpr uint32_t kBoot = 1000;

// The verdict by number, so that a failure names the expected verdict.
#define ASSERT_VERDICT(expected, actual)                                         \
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(static_cast<uint8_t>(expected),                \
                                  static_cast<uint8_t>(actual), #expected)

// Everything fine: both codes learned, the OFF code is a real off, presence known
// and not degraded, radar without error.
GateContext goodContext(uint32_t nowMs) {
  GateContext context = {};
  context.nowMs = nowMs;
  context.onCodeLearned = true;
  context.offCodeLearned = true;
  context.offCodeIsRealOff = true;
  context.presenceUnknown = false;
  context.presenceDegraded = false;
  context.radarError = false;
  return context;
}

SafetyGate bootedGate(uint32_t bootMs = kBoot) {
  SafetyGate gate;
  gate.begin(bootMs);
  return gate;
}

// A time when the boot grace and the boot compressor rest are over.
constexpr uint32_t kLate = kBoot + kCompressorRestMs + 10000;

}  // namespace

// --- Constants and texts -----------------------------------------------------

void test_constants_have_the_decided_and_proposed_values() {
  TEST_ASSERT_EQUAL_UINT32(180000UL, kCompressorRestMs);  // SR-01: 3 minutes
  TEST_ASSERT_EQUAL_UINT32(2000UL, kMinSendGapMs);
  TEST_ASSERT_EQUAL_UINT32(120000UL, kBootGraceMs);
}

void test_enum_numbers_are_the_ones_the_screen_library_repeats() {
  // lib/aura_ui/status_text formatAcLine() takes the power as a number.
  TEST_ASSERT_EQUAL_UINT8(0, static_cast<uint8_t>(AcPowerState::Unknown));
  TEST_ASSERT_EQUAL_UINT8(1, static_cast<uint8_t>(AcPowerState::Off));
  TEST_ASSERT_EQUAL_UINT8(2, static_cast<uint8_t>(AcPowerState::On));
}

void test_power_state_text() {
  TEST_ASSERT_EQUAL_STRING("unknown", acPowerStateText(AcPowerState::Unknown));
  TEST_ASSERT_EQUAL_STRING("off", acPowerStateText(AcPowerState::Off));
  TEST_ASSERT_EQUAL_STRING("on", acPowerStateText(AcPowerState::On));
  TEST_ASSERT_EQUAL_STRING("?", acPowerStateText(static_cast<AcPowerState>(9)));
}

void test_command_text() {
  TEST_ASSERT_EQUAL_STRING("off", acCommandText(AcCommand::Off));
  TEST_ASSERT_EQUAL_STRING("on", acCommandText(AcCommand::On));
  TEST_ASSERT_EQUAL_STRING("?", acCommandText(static_cast<AcCommand>(9)));
}

void test_source_text() {
  TEST_ASSERT_EQUAL_STRING("button", acSourceText(AcSource::Button));
  TEST_ASSERT_EQUAL_STRING("serial", acSourceText(AcSource::Serial));
  TEST_ASSERT_EQUAL_STRING("automation", acSourceText(AcSource::Automation));
  // SCHEMA.md ac.source: a command that came over MQTT is "app".
  TEST_ASSERT_EQUAL_STRING("app", acSourceText(AcSource::Network));
  TEST_ASSERT_EQUAL_STRING("?", acSourceText(static_cast<AcSource>(9)));
}

void test_every_verdict_has_its_own_text() {
  TEST_ASSERT_EQUAL_STRING("allowed", gateVerdictText(GateVerdict::Send));
  TEST_ASSERT_EQUAL_STRING("no code learned", gateVerdictText(GateVerdict::RefusedNoCode));
  TEST_ASSERT_EQUAL_STRING("too fast", gateVerdictText(GateVerdict::RefusedTooFast));
  TEST_ASSERT_EQUAL_STRING("compressor rest", gateVerdictText(GateVerdict::RefusedCompressorRest));
  TEST_ASSERT_EQUAL_STRING("automation never turns on",
                           gateVerdictText(GateVerdict::RefusedAutomationOn));
  TEST_ASSERT_EQUAL_STRING("boot grace", gateVerdictText(GateVerdict::RefusedBootGrace));
  TEST_ASSERT_EQUAL_STRING("presence unknown", gateVerdictText(GateVerdict::RefusedPresenceUnknown));
  TEST_ASSERT_EQUAL_STRING("presence degraded",
                           gateVerdictText(GateVerdict::RefusedPresenceDegraded));
  TEST_ASSERT_EQUAL_STRING("radar error", gateVerdictText(GateVerdict::RefusedRadarError));
  TEST_ASSERT_EQUAL_STRING("off code not a real off",
                           gateVerdictText(GateVerdict::RefusedOffCodeNotReal));
}

void test_a_verdict_outside_the_list_has_the_text_question_mark() {
  TEST_ASSERT_EQUAL_STRING("?", gateVerdictText(static_cast<GateVerdict>(99)));
}

void test_power_source_text() {
  TEST_ASSERT_EQUAL_STRING("boot", powerSourceText(PowerSource::Boot));
  TEST_ASSERT_EQUAL_STRING("sent", powerSourceText(PowerSource::Sent));
  TEST_ASSERT_EQUAL_STRING("heard", powerSourceText(PowerSource::Heard));
  TEST_ASSERT_EQUAL_STRING("?", powerSourceText(static_cast<PowerSource>(9)));
}

// --- Rule 1: no code ---------------------------------------------------------

void test_on_without_an_on_code_is_refused_for_no_code() {
  SafetyGate gate = bootedGate();
  GateContext context = goodContext(kLate);
  context.onCodeLearned = false;
  const GateDecision decision = gate.check(AcCommand::On, AcSource::Button, context);
  ASSERT_VERDICT(GateVerdict::RefusedNoCode, decision.verdict);
  TEST_ASSERT_FALSE(decision.allowed());
  TEST_ASSERT_EQUAL_UINT32(0, decision.waitMs);
}

void test_off_without_an_off_code_is_refused_for_no_code() {
  SafetyGate gate = bootedGate();
  GateContext context = goodContext(kLate);
  context.offCodeLearned = false;
  ASSERT_VERDICT(GateVerdict::RefusedNoCode,
                 gate.check(AcCommand::Off, AcSource::Serial, context).verdict);
}

void test_the_code_of_the_other_command_does_not_matter() {
  SafetyGate gate = bootedGate();
  GateContext context = goodContext(kLate);
  context.offCodeLearned = false;  // only ON is learned
  ASSERT_VERDICT(GateVerdict::Send, gate.check(AcCommand::On, AcSource::Button, context).verdict);
  context.offCodeLearned = true;
  context.onCodeLearned = false;  // only OFF is learned
  ASSERT_VERDICT(GateVerdict::Send, gate.check(AcCommand::Off, AcSource::Button, context).verdict);
}

void test_no_code_comes_before_too_fast_and_before_the_compressor_rest() {
  SafetyGate gate = bootedGate();
  gate.recordSent(AcCommand::Off, kBoot + 10);
  GateContext context = goodContext(kBoot + 11);  // too fast, and inside the rest
  context.onCodeLearned = false;
  ASSERT_VERDICT(GateVerdict::RefusedNoCode,
                 gate.check(AcCommand::On, AcSource::Button, context).verdict);
}

// --- Rule 2: too fast --------------------------------------------------------

void test_a_second_send_within_2_seconds_is_too_fast_with_the_exact_wait() {
  SafetyGate gate = bootedGate();
  gate.recordSent(AcCommand::Off, kLate);
  GateDecision decision = gate.check(AcCommand::Off, AcSource::Button, goodContext(kLate + 500));
  ASSERT_VERDICT(GateVerdict::RefusedTooFast, decision.verdict);
  TEST_ASSERT_EQUAL_UINT32(1500, decision.waitMs);
  decision = gate.check(AcCommand::Off, AcSource::Button, goodContext(kLate + 1999));
  ASSERT_VERDICT(GateVerdict::RefusedTooFast, decision.verdict);
  TEST_ASSERT_EQUAL_UINT32(1, decision.waitMs);
}

void test_a_send_exactly_2_seconds_later_is_not_too_fast() {
  SafetyGate gate = bootedGate();
  gate.recordSent(AcCommand::Off, kLate);
  const GateDecision decision =
      gate.check(AcCommand::Off, AcSource::Button, goodContext(kLate + 2000));
  ASSERT_VERDICT(GateVerdict::Send, decision.verdict);
  TEST_ASSERT_EQUAL_UINT32(0, decision.waitMs);
}

void test_too_fast_applies_across_sources() {
  SafetyGate gate = bootedGate();
  gate.recordSent(AcCommand::Off, kLate);  // sent for any source
  ASSERT_VERDICT(GateVerdict::RefusedTooFast,
                 gate.check(AcCommand::Off, AcSource::Serial, goodContext(kLate + 10)).verdict);
  ASSERT_VERDICT(GateVerdict::RefusedTooFast,
                 gate.check(AcCommand::Off, AcSource::Button, goodContext(kLate + 10)).verdict);
}

void test_too_fast_applies_to_a_manual_off_after_an_on() {
  SafetyGate gate = bootedGate();
  gate.recordSent(AcCommand::On, kLate);
  ASSERT_VERDICT(GateVerdict::RefusedTooFast,
                 gate.check(AcCommand::Off, AcSource::Button, goodContext(kLate + 500)).verdict);
}

void test_too_fast_comes_before_the_compressor_rest() {
  SafetyGate gate = bootedGate();
  gate.recordSent(AcCommand::Off, kLate);
  // An ON one second after the OFF is inside both rules: too fast is the answer.
  const GateDecision decision =
      gate.check(AcCommand::On, AcSource::Button, goodContext(kLate + 1000));
  ASSERT_VERDICT(GateVerdict::RefusedTooFast, decision.verdict);
  TEST_ASSERT_EQUAL_UINT32(1000, decision.waitMs);
}

void test_hearing_the_remote_is_not_a_transmission_of_aura() {
  SafetyGate gate = bootedGate();
  gate.recordHeard(AcPowerState::On, kLate);
  ASSERT_VERDICT(GateVerdict::Send,
                 gate.check(AcCommand::Off, AcSource::Button, goodContext(kLate + 1)).verdict);
}

void test_too_fast_wait_is_exact_across_the_millis_wrap() {
  SafetyGate gate = bootedGate();
  const uint32_t sentAt = UINT32_MAX - 500;
  gate.recordSent(AcCommand::Off, sentAt);
  // 1000 ms later, after the wrap: now is 499, the elapsed time is still 1000.
  const uint32_t now = sentAt + 1000;
  TEST_ASSERT_TRUE(now < sentAt);
  const GateDecision decision = gate.check(AcCommand::Off, AcSource::Button, goodContext(now));
  ASSERT_VERDICT(GateVerdict::RefusedTooFast, decision.verdict);
  TEST_ASSERT_EQUAL_UINT32(1000, decision.waitMs);
  ASSERT_VERDICT(GateVerdict::Send,
                 gate.check(AcCommand::Off, AcSource::Button, goodContext(sentAt + 2000)).verdict);
}

// --- Rule 3: compressor rest -------------------------------------------------

void test_boot_counts_as_an_off_so_on_is_refused_right_after_boot() {
  SafetyGate gate = bootedGate();
  const GateDecision decision = gate.check(AcCommand::On, AcSource::Button, goodContext(kBoot));
  ASSERT_VERDICT(GateVerdict::RefusedCompressorRest, decision.verdict);
  TEST_ASSERT_EQUAL_UINT32(kCompressorRestMs, decision.waitMs);
}

void test_boot_rest_ends_exactly_after_3_minutes() {
  SafetyGate gate = bootedGate();
  GateDecision decision =
      gate.check(AcCommand::On, AcSource::Serial, goodContext(kBoot + kCompressorRestMs - 1));
  ASSERT_VERDICT(GateVerdict::RefusedCompressorRest, decision.verdict);
  TEST_ASSERT_EQUAL_UINT32(1, decision.waitMs);
  decision = gate.check(AcCommand::On, AcSource::Serial, goodContext(kBoot + kCompressorRestMs));
  ASSERT_VERDICT(GateVerdict::Send, decision.verdict);
  TEST_ASSERT_EQUAL_UINT32(0, decision.waitMs);
}

void test_boot_rest_applies_to_the_button_and_to_serial() {
  SafetyGate gate = bootedGate();
  ASSERT_VERDICT(GateVerdict::RefusedCompressorRest,
                 gate.check(AcCommand::On, AcSource::Button, goodContext(kBoot + 5000)).verdict);
  ASSERT_VERDICT(GateVerdict::RefusedCompressorRest,
                 gate.check(AcCommand::On, AcSource::Serial, goodContext(kBoot + 5000)).verdict);
}

void test_boot_rest_comes_before_the_automation_on_rule() {
  SafetyGate gate = bootedGate();
  // Inside the rest: the rest is the answer, for automation too.
  ASSERT_VERDICT(GateVerdict::RefusedCompressorRest,
                 gate.check(AcCommand::On, AcSource::Automation, goodContext(kBoot + 5000)).verdict);
  // After the rest: automation is still not allowed to turn the AC on.
  ASSERT_VERDICT(GateVerdict::RefusedAutomationOn,
                 gate.check(AcCommand::On, AcSource::Automation, goodContext(kLate)).verdict);
}

void test_an_off_that_aura_sent_starts_a_new_rest() {
  SafetyGate gate = bootedGate();
  gate.recordSent(AcCommand::Off, kLate);
  const GateDecision decision =
      gate.check(AcCommand::On, AcSource::Button, goodContext(kLate + 2000));
  ASSERT_VERDICT(GateVerdict::RefusedCompressorRest, decision.verdict);
  TEST_ASSERT_EQUAL_UINT32(kCompressorRestMs - 2000, decision.waitMs);
}

void test_an_off_heard_from_the_remote_starts_a_new_rest() {
  SafetyGate gate = bootedGate();
  gate.recordHeard(AcPowerState::Off, kLate);
  const GateDecision decision =
      gate.check(AcCommand::On, AcSource::Serial, goodContext(kLate + 1));
  ASSERT_VERDICT(GateVerdict::RefusedCompressorRest, decision.verdict);
  TEST_ASSERT_EQUAL_UINT32(kCompressorRestMs - 1, decision.waitMs);
}

void test_a_later_off_restarts_the_rest_from_that_off() {
  SafetyGate gate = bootedGate();
  gate.recordSent(AcCommand::Off, kLate);
  gate.recordHeard(AcPowerState::Off, kLate + 60000);
  // 100 s after the first OFF, 40 s after the heard one.
  const GateDecision decision =
      gate.check(AcCommand::On, AcSource::Button, goodContext(kLate + 100000));
  ASSERT_VERDICT(GateVerdict::RefusedCompressorRest, decision.verdict);
  TEST_ASSERT_EQUAL_UINT32(kCompressorRestMs - 40000, decision.waitMs);
}

void test_an_on_that_aura_sent_does_not_move_the_last_off() {
  SafetyGate gate = bootedGate();
  gate.recordSent(AcCommand::Off, kLate);
  gate.recordSent(AcCommand::On, kLate + kCompressorRestMs);
  TEST_ASSERT_EQUAL_UINT32(0, gate.compressorWaitLeftMs(kLate + kCompressorRestMs + 1));
}

void test_an_on_heard_from_the_remote_does_not_end_the_rest() {
  SafetyGate gate = bootedGate();
  gate.recordSent(AcCommand::Off, kLate);
  gate.recordHeard(AcPowerState::On, kLate + 5000);  // the remote ignores the rest
  ASSERT_VERDICT(GateVerdict::RefusedCompressorRest,
                 gate.check(AcCommand::On, AcSource::Button, goodContext(kLate + 6000)).verdict);
}

void test_compressor_wait_left_counts_down_to_zero() {
  SafetyGate gate = bootedGate();
  TEST_ASSERT_EQUAL_UINT32(kCompressorRestMs, gate.compressorWaitLeftMs(kBoot));
  TEST_ASSERT_EQUAL_UINT32(kCompressorRestMs - 5000, gate.compressorWaitLeftMs(kBoot + 5000));
  TEST_ASSERT_EQUAL_UINT32(1, gate.compressorWaitLeftMs(kBoot + kCompressorRestMs - 1));
  TEST_ASSERT_EQUAL_UINT32(0, gate.compressorWaitLeftMs(kBoot + kCompressorRestMs));
  TEST_ASSERT_EQUAL_UINT32(0, gate.compressorWaitLeftMs(kBoot + kCompressorRestMs + 1));
}

void test_compressor_rest_is_exact_across_the_millis_wrap() {
  const uint32_t bootAt = UINT32_MAX - 1000;
  SafetyGate gate = bootedGate(bootAt);
  const uint32_t almost = bootAt + kCompressorRestMs - 1;  // wrapped past 0
  TEST_ASSERT_TRUE(almost < bootAt);
  const GateDecision decision = gate.check(AcCommand::On, AcSource::Button, goodContext(almost));
  ASSERT_VERDICT(GateVerdict::RefusedCompressorRest, decision.verdict);
  TEST_ASSERT_EQUAL_UINT32(1, decision.waitMs);
  ASSERT_VERDICT(
      GateVerdict::Send,
      gate.check(AcCommand::On, AcSource::Button, goodContext(bootAt + kCompressorRestMs)).verdict);
}

void test_hearing_unknown_changes_nothing_about_the_rest() {
  SafetyGate gate = bootedGate();
  gate.recordSent(AcCommand::Off, kLate);
  gate.recordHeard(AcPowerState::Unknown, kLate + 100000);
  TEST_ASSERT_EQUAL_UINT32(kCompressorRestMs - 100000, gate.compressorWaitLeftMs(kLate + 100000));
}

// --- Rule 4: automation never turns the AC on --------------------------------

void test_automation_on_is_refused_even_when_everything_else_is_fine() {
  SafetyGate gate = bootedGate();
  const GateDecision decision =
      gate.check(AcCommand::On, AcSource::Automation, goodContext(kLate));
  ASSERT_VERDICT(GateVerdict::RefusedAutomationOn, decision.verdict);
  TEST_ASSERT_EQUAL_UINT32(0, decision.waitMs);
}

void test_the_button_and_serial_may_turn_the_ac_on_after_the_rest() {
  SafetyGate gate = bootedGate();
  ASSERT_VERDICT(GateVerdict::Send,
                 gate.check(AcCommand::On, AcSource::Button, goodContext(kLate)).verdict);
  ASSERT_VERDICT(GateVerdict::Send,
                 gate.check(AcCommand::On, AcSource::Serial, goodContext(kLate)).verdict);
}

void test_a_manual_on_ignores_presence_radar_and_the_off_code() {
  SafetyGate gate = bootedGate();
  GateContext context = goodContext(kLate);
  context.presenceUnknown = true;
  context.presenceDegraded = true;
  context.radarError = true;
  context.offCodeIsRealOff = false;
  ASSERT_VERDICT(GateVerdict::Send, gate.check(AcCommand::On, AcSource::Button, context).verdict);
}

// --- Rule 5: automation OFF only -----------------------------------------------

void test_automation_off_is_refused_within_the_boot_grace() {
  SafetyGate gate = bootedGate();
  ASSERT_VERDICT(
      GateVerdict::RefusedBootGrace,
      gate.check(AcCommand::Off, AcSource::Automation, goodContext(kBoot + kBootGraceMs - 1))
          .verdict);
}

void test_automation_off_is_allowed_exactly_at_the_end_of_the_boot_grace() {
  SafetyGate gate = bootedGate();
  ASSERT_VERDICT(
      GateVerdict::Send,
      gate.check(AcCommand::Off, AcSource::Automation, goodContext(kBoot + kBootGraceMs)).verdict);
}

void test_automation_off_is_refused_while_presence_is_unknown() {
  SafetyGate gate = bootedGate();
  GateContext context = goodContext(kLate);
  context.presenceUnknown = true;
  ASSERT_VERDICT(GateVerdict::RefusedPresenceUnknown,
                 gate.check(AcCommand::Off, AcSource::Automation, context).verdict);
}

void test_automation_off_is_refused_while_presence_is_degraded() {
  SafetyGate gate = bootedGate();
  GateContext context = goodContext(kLate);
  context.presenceDegraded = true;
  ASSERT_VERDICT(GateVerdict::RefusedPresenceDegraded,
                 gate.check(AcCommand::Off, AcSource::Automation, context).verdict);
}

void test_automation_off_is_refused_while_the_radar_is_in_error() {
  SafetyGate gate = bootedGate();
  GateContext context = goodContext(kLate);
  context.radarError = true;
  ASSERT_VERDICT(GateVerdict::RefusedRadarError,
                 gate.check(AcCommand::Off, AcSource::Automation, context).verdict);
}

void test_automation_off_is_refused_when_the_off_code_is_not_a_real_off() {
  SafetyGate gate = bootedGate();
  GateContext context = goodContext(kLate);
  context.offCodeIsRealOff = false;
  ASSERT_VERDICT(GateVerdict::RefusedOffCodeNotReal,
                 gate.check(AcCommand::Off, AcSource::Automation, context).verdict);
}

void test_automation_off_with_everything_fine_is_sent() {
  SafetyGate gate = bootedGate();
  const GateDecision decision =
      gate.check(AcCommand::Off, AcSource::Automation, goodContext(kLate));
  ASSERT_VERDICT(GateVerdict::Send, decision.verdict);
  TEST_ASSERT_TRUE(decision.allowed());
  TEST_ASSERT_EQUAL_UINT32(0, decision.waitMs);
}

void test_the_automation_refusals_come_in_the_written_order() {
  SafetyGate gate = bootedGate();
  GateContext context = goodContext(kBoot + 1);  // inside the boot grace
  context.presenceUnknown = true;
  context.presenceDegraded = true;
  context.radarError = true;
  context.offCodeIsRealOff = false;
  ASSERT_VERDICT(GateVerdict::RefusedBootGrace,
                 gate.check(AcCommand::Off, AcSource::Automation, context).verdict);
  context.nowMs = kLate;
  ASSERT_VERDICT(GateVerdict::RefusedPresenceUnknown,
                 gate.check(AcCommand::Off, AcSource::Automation, context).verdict);
  context.presenceUnknown = false;
  ASSERT_VERDICT(GateVerdict::RefusedPresenceDegraded,
                 gate.check(AcCommand::Off, AcSource::Automation, context).verdict);
  context.presenceDegraded = false;
  ASSERT_VERDICT(GateVerdict::RefusedRadarError,
                 gate.check(AcCommand::Off, AcSource::Automation, context).verdict);
  context.radarError = false;
  ASSERT_VERDICT(GateVerdict::RefusedOffCodeNotReal,
                 gate.check(AcCommand::Off, AcSource::Automation, context).verdict);
  context.offCodeIsRealOff = true;
  ASSERT_VERDICT(GateVerdict::Send, gate.check(AcCommand::Off, AcSource::Automation, context).verdict);
}

void test_automation_off_without_a_code_or_too_fast_is_refused_before_rule_5() {
  SafetyGate gate = bootedGate();
  GateContext context = goodContext(kBoot + 1);  // boot grace
  context.offCodeLearned = false;
  ASSERT_VERDICT(GateVerdict::RefusedNoCode,
                 gate.check(AcCommand::Off, AcSource::Automation, context).verdict);
  gate.recordSent(AcCommand::On, kBoot);
  context.offCodeLearned = true;
  ASSERT_VERDICT(GateVerdict::RefusedTooFast,
                 gate.check(AcCommand::Off, AcSource::Automation, context).verdict);
}

// --- Rule 6: a manual off is always allowed ------------------------------------

void test_a_manual_off_is_allowed_during_the_boot_grace() {
  SafetyGate gate = bootedGate();
  ASSERT_VERDICT(GateVerdict::Send,
                 gate.check(AcCommand::Off, AcSource::Button, goodContext(kBoot + 1)).verdict);
  ASSERT_VERDICT(GateVerdict::Send,
                 gate.check(AcCommand::Off, AcSource::Serial, goodContext(kBoot + 1)).verdict);
}

void test_a_manual_off_is_allowed_with_presence_unknown_degraded_radar_error_or_a_toggle_code() {
  SafetyGate gate = bootedGate();
  GateContext context = goodContext(kBoot + 1);
  context.presenceUnknown = true;
  context.presenceDegraded = true;
  context.radarError = true;
  context.offCodeIsRealOff = false;
  ASSERT_VERDICT(GateVerdict::Send, gate.check(AcCommand::Off, AcSource::Button, context).verdict);
  ASSERT_VERDICT(GateVerdict::Send, gate.check(AcCommand::Off, AcSource::Serial, context).verdict);
}

void test_a_manual_off_is_not_held_back_by_the_compressor_rest() {
  SafetyGate gate = bootedGate();
  gate.recordSent(AcCommand::Off, kLate);
  ASSERT_VERDICT(GateVerdict::Send,
                 gate.check(AcCommand::Off, AcSource::Button, goodContext(kLate + 2000)).verdict);
}

// --- Source Network (an AC command from MQTT): treated like a manual source ---------
// It is not the automation: rules 1, 2, and 3 apply, rules 4 and 5 do not, and a
// manual OFF is always allowed (rule 6).

void test_network_on_after_the_rest_is_sent() {
  SafetyGate gate = bootedGate();
  ASSERT_VERDICT(GateVerdict::Send,
                 gate.check(AcCommand::On, AcSource::Network, goodContext(kLate)).verdict);
}

void test_network_on_within_the_boot_rest_is_refused_with_the_exact_wait() {
  SafetyGate gate = bootedGate();
  const GateDecision decision =
      gate.check(AcCommand::On, AcSource::Network, goodContext(kBoot + 5000));
  ASSERT_VERDICT(GateVerdict::RefusedCompressorRest, decision.verdict);
  TEST_ASSERT_EQUAL_UINT32(kCompressorRestMs - 5000, decision.waitMs);
}

void test_network_on_after_an_off_that_was_sent_is_refused_until_the_rest_is_over() {
  SafetyGate gate = bootedGate();
  gate.recordSent(AcCommand::Off, kLate);
  const GateDecision early =
      gate.check(AcCommand::On, AcSource::Network, goodContext(kLate + 3000));
  ASSERT_VERDICT(GateVerdict::RefusedCompressorRest, early.verdict);
  TEST_ASSERT_EQUAL_UINT32(kCompressorRestMs - 3000, early.waitMs);
  // Exactly at the end of the rest it is allowed.
  ASSERT_VERDICT(GateVerdict::Send,
                 gate.check(AcCommand::On, AcSource::Network,
                            goodContext(kLate + kCompressorRestMs)).verdict);
}

void test_network_without_a_code_is_refused_for_no_code() {
  SafetyGate gate = bootedGate();
  GateContext context = goodContext(kLate);
  context.onCodeLearned = false;
  context.offCodeLearned = false;
  ASSERT_VERDICT(GateVerdict::RefusedNoCode,
                 gate.check(AcCommand::On, AcSource::Network, context).verdict);
  ASSERT_VERDICT(GateVerdict::RefusedNoCode,
                 gate.check(AcCommand::Off, AcSource::Network, context).verdict);
}

void test_a_network_command_right_after_another_send_is_too_fast() {
  SafetyGate gate = bootedGate();
  gate.recordSent(AcCommand::Off, kLate);
  const GateDecision decision =
      gate.check(AcCommand::Off, AcSource::Network, goodContext(kLate + 500));
  ASSERT_VERDICT(GateVerdict::RefusedTooFast, decision.verdict);
  TEST_ASSERT_EQUAL_UINT32(kMinSendGapMs - 500, decision.waitMs);
}

void test_a_network_off_is_allowed_during_the_boot_grace() {
  SafetyGate gate = bootedGate();
  ASSERT_VERDICT(GateVerdict::Send,
                 gate.check(AcCommand::Off, AcSource::Network, goodContext(kBoot + 1)).verdict);
}

void test_a_network_off_is_allowed_with_presence_unknown_degraded_radar_error_or_a_toggle_code() {
  SafetyGate gate = bootedGate();
  GateContext context = goodContext(kBoot + 1);
  context.presenceUnknown = true;
  context.presenceDegraded = true;
  context.radarError = true;
  context.offCodeIsRealOff = false;
  ASSERT_VERDICT(GateVerdict::Send, gate.check(AcCommand::Off, AcSource::Network, context).verdict);
}

void test_a_network_off_is_not_held_back_by_the_compressor_rest() {
  SafetyGate gate = bootedGate();
  gate.recordSent(AcCommand::Off, kLate);
  ASSERT_VERDICT(GateVerdict::Send,
                 gate.check(AcCommand::Off, AcSource::Network, goodContext(kLate + 2000)).verdict);
}

void test_a_network_on_ignores_presence_radar_and_the_off_code() {
  SafetyGate gate = bootedGate();
  GateContext context = goodContext(kLate);
  context.presenceUnknown = true;
  context.presenceDegraded = true;
  context.radarError = true;
  context.offCodeIsRealOff = false;
  ASSERT_VERDICT(GateVerdict::Send, gate.check(AcCommand::On, AcSource::Network, context).verdict);
}

void test_network_gives_the_same_verdict_as_the_button_in_every_case() {
  // The gate must not treat the network any differently from a manual source.
  const AcCommand commands[] = {AcCommand::On, AcCommand::Off};
  const uint32_t times[] = {kBoot + 1, kBoot + 5000, kLate, kLate + 1000};
  for (const AcCommand command : commands) {
    for (const uint32_t time : times) {
      SafetyGate a = bootedGate();
      SafetyGate b = bootedGate();
      a.recordSent(AcCommand::Off, kLate);
      b.recordSent(AcCommand::Off, kLate);
      const GateDecision viaNetwork = a.check(command, AcSource::Network, goodContext(time));
      const GateDecision viaButton = b.check(command, AcSource::Button, goodContext(time));
      ASSERT_VERDICT(viaButton.verdict, viaNetwork.verdict);
      TEST_ASSERT_EQUAL_UINT32(viaButton.waitMs, viaNetwork.waitMs);
    }
  }
}

// --- Known power -------------------------------------------------------------

void test_the_known_power_is_unknown_after_begin_and_comes_from_boot() {
  const SafetyGate gate = bootedGate();
  TEST_ASSERT_TRUE(gate.knownPower() == AcPowerState::Unknown);
  TEST_ASSERT_TRUE(gate.powerSource() == PowerSource::Boot);
  TEST_ASSERT_EQUAL_UINT32(0, gate.sentCount());
}

void test_the_known_power_follows_what_was_sent() {
  SafetyGate gate = bootedGate();
  gate.recordSent(AcCommand::On, kLate);
  TEST_ASSERT_TRUE(gate.knownPower() == AcPowerState::On);
  TEST_ASSERT_TRUE(gate.powerSource() == PowerSource::Sent);
  gate.recordSent(AcCommand::Off, kLate + 5000);
  TEST_ASSERT_TRUE(gate.knownPower() == AcPowerState::Off);
  TEST_ASSERT_EQUAL_UINT32(2, gate.sentCount());
}

void test_the_known_power_follows_what_was_heard() {
  SafetyGate gate = bootedGate();
  gate.recordHeard(AcPowerState::On, kLate);
  TEST_ASSERT_TRUE(gate.knownPower() == AcPowerState::On);
  TEST_ASSERT_TRUE(gate.powerSource() == PowerSource::Heard);
  gate.recordHeard(AcPowerState::Off, kLate + 1);
  TEST_ASSERT_TRUE(gate.knownPower() == AcPowerState::Off);
  TEST_ASSERT_EQUAL_UINT32(0, gate.sentCount());  // hearing is not a transmission
}

void test_hearing_unknown_keeps_the_known_power_and_its_source() {
  SafetyGate gate = bootedGate();
  gate.recordSent(AcCommand::On, kLate);
  gate.recordHeard(AcPowerState::Unknown, kLate + 10);
  TEST_ASSERT_TRUE(gate.knownPower() == AcPowerState::On);
  TEST_ASSERT_TRUE(gate.powerSource() == PowerSource::Sent);
}

void test_the_last_off_time_is_the_boot_then_the_latest_off() {
  SafetyGate gate = bootedGate();
  TEST_ASSERT_EQUAL_UINT32(kBoot, gate.lastOffMs());
  gate.recordSent(AcCommand::Off, kLate);
  TEST_ASSERT_EQUAL_UINT32(kLate, gate.lastOffMs());
  gate.recordHeard(AcPowerState::Off, kLate + 7);
  TEST_ASSERT_EQUAL_UINT32(kLate + 7, gate.lastOffMs());
  gate.recordSent(AcCommand::On, kLate + 100);
  TEST_ASSERT_EQUAL_UINT32(kLate + 7, gate.lastOffMs());
}

void test_begin_again_forgets_everything() {
  SafetyGate gate = bootedGate();
  gate.recordSent(AcCommand::Off, kLate);
  gate.begin(5000);
  TEST_ASSERT_TRUE(gate.knownPower() == AcPowerState::Unknown);
  TEST_ASSERT_EQUAL_UINT32(0, gate.sentCount());
  TEST_ASSERT_EQUAL_UINT32(5000, gate.lastOffMs());
  ASSERT_VERDICT(GateVerdict::Send,
                 gate.check(AcCommand::Off, AcSource::Button, goodContext(5001)).verdict);
}

// --- update(): the rules that count time stay right after 49.7 days -----------------

void test_update_does_not_end_a_rule_that_is_still_running() {
  SafetyGate gate = bootedGate();
  gate.update(kBoot + 1);
  ASSERT_VERDICT(GateVerdict::RefusedBootGrace,
                 gate.check(AcCommand::Off, AcSource::Automation, goodContext(kBoot + 2)).verdict);
  ASSERT_VERDICT(GateVerdict::RefusedCompressorRest,
                 gate.check(AcCommand::On, AcSource::Button, goodContext(kBoot + 2)).verdict);
  gate.recordSent(AcCommand::Off, kBoot + 3);
  gate.update(kBoot + 4);
  ASSERT_VERDICT(GateVerdict::RefusedTooFast,
                 gate.check(AcCommand::Off, AcSource::Button, goodContext(kBoot + 5)).verdict);
}

void test_after_update_the_boot_grace_does_not_come_back_when_millis_wraps_around_to_the_boot_time() {
  SafetyGate gate = bootedGate();
  gate.update(kBoot + kBootGraceMs);  // the loop calls it on every pass
  // 2^32 ms later (49.7 days) the unsigned difference to the boot time is 0 again.
  ASSERT_VERDICT(GateVerdict::Send,
                 gate.check(AcCommand::Off, AcSource::Automation, goodContext(kBoot)).verdict);
}

void test_after_update_the_boot_rest_does_not_come_back_when_millis_wraps_around() {
  SafetyGate gate = bootedGate();
  gate.update(kBoot + kCompressorRestMs);
  ASSERT_VERDICT(GateVerdict::Send,
                 gate.check(AcCommand::On, AcSource::Button, goodContext(kBoot)).verdict);
  TEST_ASSERT_EQUAL_UINT32(0, gate.compressorWaitLeftMs(kBoot));
}

void test_after_update_the_send_gap_does_not_come_back_when_millis_wraps_around() {
  SafetyGate gate = bootedGate();
  gate.recordSent(AcCommand::Off, kLate);
  gate.update(kLate + kMinSendGapMs);
  ASSERT_VERDICT(GateVerdict::Send,
                 gate.check(AcCommand::Off, AcSource::Button, goodContext(kLate)).verdict);
}

void test_a_new_off_starts_the_rest_again_after_it_was_over() {
  SafetyGate gate = bootedGate();
  gate.update(kBoot + kCompressorRestMs);  // the boot rest is over and latched
  gate.recordHeard(AcPowerState::Off, kLate);
  ASSERT_VERDICT(GateVerdict::RefusedCompressorRest,
                 gate.check(AcCommand::On, AcSource::Button, goodContext(kLate + 10)).verdict);
}

// --- Checks of a learned code (ac_code_check.h) --------------------------------

void test_an_on_code_that_reads_as_on_is_accepted() {
  TEST_ASSERT_TRUE(checkLearnedCode(AcCommand::On, AcPowerState::On) == LearnCheck::Accept);
}

void test_an_on_code_that_cannot_be_read_is_accepted_as_unreadable() {
  TEST_ASSERT_TRUE(checkLearnedCode(AcCommand::On, AcPowerState::Unknown) ==
                   LearnCheck::AcceptUnreadable);
}

void test_an_on_code_that_reads_as_off_is_rejected() {
  TEST_ASSERT_TRUE(checkLearnedCode(AcCommand::On, AcPowerState::Off) == LearnCheck::RejectIsOff);
}

void test_an_off_code_that_reads_as_off_is_accepted() {
  TEST_ASSERT_TRUE(checkLearnedCode(AcCommand::Off, AcPowerState::Off) == LearnCheck::Accept);
}

void test_an_off_code_that_cannot_be_read_is_accepted_as_unreadable() {
  TEST_ASSERT_TRUE(checkLearnedCode(AcCommand::Off, AcPowerState::Unknown) ==
                   LearnCheck::AcceptUnreadable);
}

void test_an_off_code_that_reads_as_on_is_rejected() {
  TEST_ASSERT_TRUE(checkLearnedCode(AcCommand::Off, AcPowerState::On) == LearnCheck::RejectIsOn);
}

void test_only_a_readable_off_is_a_real_off() {
  TEST_ASSERT_TRUE(isRealOff(AcPowerState::Off));
  TEST_ASSERT_FALSE(isRealOff(AcPowerState::Unknown));
  TEST_ASSERT_FALSE(isRealOff(AcPowerState::On));
}

void test_equal_raw_timings_match() {
  const uint16_t a[] = {9000, 4500, 560, 560, 560, 1690};
  TEST_ASSERT_TRUE(rawTimingsMatch(a, 6, a, 6, kRawMatchTolerancePercent));
}

void test_raw_timings_within_the_tolerance_match() {
  const uint16_t a[] = {1000, 400, 800};
  // The first pair is exactly 25 percent of the larger value apart: the limit.
  const uint16_t b[] = {750, 500, 1000};
  TEST_ASSERT_EQUAL_UINT8(25, kRawMatchTolerancePercent);
  TEST_ASSERT_TRUE(rawTimingsMatch(a, 3, b, 3, kRawMatchTolerancePercent));
}

void test_a_raw_timing_one_microsecond_beyond_the_tolerance_does_not_match() {
  const uint16_t a[] = {1000, 400, 800};
  const uint16_t b[] = {749, 400, 800};
  TEST_ASSERT_FALSE(rawTimingsMatch(a, 3, b, 3, kRawMatchTolerancePercent));
}

void test_raw_timings_of_different_length_do_not_match() {
  const uint16_t a[] = {1000, 400, 800, 400};
  TEST_ASSERT_FALSE(rawTimingsMatch(a, 4, a, 3, kRawMatchTolerancePercent));
}

void test_empty_raw_timings_do_not_match() {
  const uint16_t a[] = {1000};
  TEST_ASSERT_FALSE(rawTimingsMatch(a, 0, a, 0, kRawMatchTolerancePercent));
  TEST_ASSERT_FALSE(rawTimingsMatch(nullptr, 3, a, 1, kRawMatchTolerancePercent));
}

void test_raw_timing_compare_does_not_overflow_with_the_largest_values() {
  const uint16_t a[] = {65535, 65535};
  const uint16_t b[] = {49151, 65535};  // 16384 apart: just beyond 25 percent of 65535
  TEST_ASSERT_TRUE(rawTimingsMatch(a, 2, a, 2, kRawMatchTolerancePercent));
  TEST_ASSERT_FALSE(rawTimingsMatch(a, 2, b, 2, kRawMatchTolerancePercent));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_constants_have_the_decided_and_proposed_values);
  RUN_TEST(test_enum_numbers_are_the_ones_the_screen_library_repeats);
  RUN_TEST(test_power_state_text);
  RUN_TEST(test_command_text);
  RUN_TEST(test_source_text);
  RUN_TEST(test_every_verdict_has_its_own_text);
  RUN_TEST(test_a_verdict_outside_the_list_has_the_text_question_mark);
  RUN_TEST(test_power_source_text);
  RUN_TEST(test_on_without_an_on_code_is_refused_for_no_code);
  RUN_TEST(test_off_without_an_off_code_is_refused_for_no_code);
  RUN_TEST(test_the_code_of_the_other_command_does_not_matter);
  RUN_TEST(test_no_code_comes_before_too_fast_and_before_the_compressor_rest);
  RUN_TEST(test_a_second_send_within_2_seconds_is_too_fast_with_the_exact_wait);
  RUN_TEST(test_a_send_exactly_2_seconds_later_is_not_too_fast);
  RUN_TEST(test_too_fast_applies_across_sources);
  RUN_TEST(test_too_fast_applies_to_a_manual_off_after_an_on);
  RUN_TEST(test_too_fast_comes_before_the_compressor_rest);
  RUN_TEST(test_hearing_the_remote_is_not_a_transmission_of_aura);
  RUN_TEST(test_too_fast_wait_is_exact_across_the_millis_wrap);
  RUN_TEST(test_boot_counts_as_an_off_so_on_is_refused_right_after_boot);
  RUN_TEST(test_boot_rest_ends_exactly_after_3_minutes);
  RUN_TEST(test_boot_rest_applies_to_the_button_and_to_serial);
  RUN_TEST(test_boot_rest_comes_before_the_automation_on_rule);
  RUN_TEST(test_an_off_that_aura_sent_starts_a_new_rest);
  RUN_TEST(test_an_off_heard_from_the_remote_starts_a_new_rest);
  RUN_TEST(test_a_later_off_restarts_the_rest_from_that_off);
  RUN_TEST(test_an_on_that_aura_sent_does_not_move_the_last_off);
  RUN_TEST(test_an_on_heard_from_the_remote_does_not_end_the_rest);
  RUN_TEST(test_compressor_wait_left_counts_down_to_zero);
  RUN_TEST(test_compressor_rest_is_exact_across_the_millis_wrap);
  RUN_TEST(test_hearing_unknown_changes_nothing_about_the_rest);
  RUN_TEST(test_automation_on_is_refused_even_when_everything_else_is_fine);
  RUN_TEST(test_the_button_and_serial_may_turn_the_ac_on_after_the_rest);
  RUN_TEST(test_a_manual_on_ignores_presence_radar_and_the_off_code);
  RUN_TEST(test_automation_off_is_refused_within_the_boot_grace);
  RUN_TEST(test_automation_off_is_allowed_exactly_at_the_end_of_the_boot_grace);
  RUN_TEST(test_automation_off_is_refused_while_presence_is_unknown);
  RUN_TEST(test_automation_off_is_refused_while_presence_is_degraded);
  RUN_TEST(test_automation_off_is_refused_while_the_radar_is_in_error);
  RUN_TEST(test_automation_off_is_refused_when_the_off_code_is_not_a_real_off);
  RUN_TEST(test_automation_off_with_everything_fine_is_sent);
  RUN_TEST(test_the_automation_refusals_come_in_the_written_order);
  RUN_TEST(test_automation_off_without_a_code_or_too_fast_is_refused_before_rule_5);
  RUN_TEST(test_a_manual_off_is_allowed_during_the_boot_grace);
  RUN_TEST(test_a_manual_off_is_allowed_with_presence_unknown_degraded_radar_error_or_a_toggle_code);
  RUN_TEST(test_a_manual_off_is_not_held_back_by_the_compressor_rest);
  RUN_TEST(test_network_on_after_the_rest_is_sent);
  RUN_TEST(test_network_on_within_the_boot_rest_is_refused_with_the_exact_wait);
  RUN_TEST(test_network_on_after_an_off_that_was_sent_is_refused_until_the_rest_is_over);
  RUN_TEST(test_network_without_a_code_is_refused_for_no_code);
  RUN_TEST(test_a_network_command_right_after_another_send_is_too_fast);
  RUN_TEST(test_a_network_off_is_allowed_during_the_boot_grace);
  RUN_TEST(test_a_network_off_is_allowed_with_presence_unknown_degraded_radar_error_or_a_toggle_code);
  RUN_TEST(test_a_network_off_is_not_held_back_by_the_compressor_rest);
  RUN_TEST(test_a_network_on_ignores_presence_radar_and_the_off_code);
  RUN_TEST(test_network_gives_the_same_verdict_as_the_button_in_every_case);
  RUN_TEST(test_the_known_power_is_unknown_after_begin_and_comes_from_boot);
  RUN_TEST(test_the_known_power_follows_what_was_sent);
  RUN_TEST(test_the_known_power_follows_what_was_heard);
  RUN_TEST(test_hearing_unknown_keeps_the_known_power_and_its_source);
  RUN_TEST(test_the_last_off_time_is_the_boot_then_the_latest_off);
  RUN_TEST(test_begin_again_forgets_everything);
  RUN_TEST(test_update_does_not_end_a_rule_that_is_still_running);
  RUN_TEST(test_after_update_the_boot_grace_does_not_come_back_when_millis_wraps_around_to_the_boot_time);
  RUN_TEST(test_after_update_the_boot_rest_does_not_come_back_when_millis_wraps_around);
  RUN_TEST(test_after_update_the_send_gap_does_not_come_back_when_millis_wraps_around);
  RUN_TEST(test_a_new_off_starts_the_rest_again_after_it_was_over);
  RUN_TEST(test_an_on_code_that_reads_as_on_is_accepted);
  RUN_TEST(test_an_on_code_that_cannot_be_read_is_accepted_as_unreadable);
  RUN_TEST(test_an_on_code_that_reads_as_off_is_rejected);
  RUN_TEST(test_an_off_code_that_reads_as_off_is_accepted);
  RUN_TEST(test_an_off_code_that_cannot_be_read_is_accepted_as_unreadable);
  RUN_TEST(test_an_off_code_that_reads_as_on_is_rejected);
  RUN_TEST(test_only_a_readable_off_is_a_real_off);
  RUN_TEST(test_equal_raw_timings_match);
  RUN_TEST(test_raw_timings_within_the_tolerance_match);
  RUN_TEST(test_a_raw_timing_one_microsecond_beyond_the_tolerance_does_not_match);
  RUN_TEST(test_raw_timings_of_different_length_do_not_match);
  RUN_TEST(test_empty_raw_timings_do_not_match);
  RUN_TEST(test_raw_timing_compare_does_not_overflow_with_the_largest_values);
  return UNITY_END();
}
