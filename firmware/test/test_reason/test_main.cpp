// Unit tests of the SCHEMA reason strings (lib/aura_net/reason). Run on the computer:
// pio test -e native
//
// SCHEMA.md v0.2 lists the reasons of cmd_refused and cmd/result. Each GateVerdict
// maps to one of them. The dashboard matches these strings exactly, so every one is
// pinned here.

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <unity.h>

#include "ac_types.h"
#include "reason.h"
#include "safety_gate.h"

extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

void test_every_refusal_maps_to_its_schema_reason() {
  TEST_ASSERT_EQUAL_STRING("no_code", schemaReason(GateVerdict::RefusedNoCode));
  TEST_ASSERT_EQUAL_STRING("too_fast", schemaReason(GateVerdict::RefusedTooFast));
  TEST_ASSERT_EQUAL_STRING("compressor_wait", schemaReason(GateVerdict::RefusedCompressorRest));
  TEST_ASSERT_EQUAL_STRING("automation_on", schemaReason(GateVerdict::RefusedAutomationOn));
  TEST_ASSERT_EQUAL_STRING("boot_grace", schemaReason(GateVerdict::RefusedBootGrace));
  TEST_ASSERT_EQUAL_STRING("presence_unknown", schemaReason(GateVerdict::RefusedPresenceUnknown));
  TEST_ASSERT_EQUAL_STRING("presence_degraded", schemaReason(GateVerdict::RefusedPresenceDegraded));
  TEST_ASSERT_EQUAL_STRING("sensor_error", schemaReason(GateVerdict::RefusedRadarError));
  TEST_ASSERT_EQUAL_STRING("off_code_not_real", schemaReason(GateVerdict::RefusedOffCodeNotReal));
}

void test_send_has_no_reason() {
  TEST_ASSERT_NULL(schemaReason(GateVerdict::Send));
}

void test_a_verdict_outside_the_list_maps_to_invalid() {
  TEST_ASSERT_EQUAL_STRING("invalid", schemaReason(static_cast<GateVerdict>(99)));
}

void test_the_old_unknown_code_reason_is_gone() {
  const GateVerdict all[] = {
      GateVerdict::RefusedNoCode,         GateVerdict::RefusedTooFast,
      GateVerdict::RefusedCompressorRest, GateVerdict::RefusedAutomationOn,
      GateVerdict::RefusedBootGrace,      GateVerdict::RefusedPresenceUnknown,
      GateVerdict::RefusedPresenceDegraded, GateVerdict::RefusedRadarError,
      GateVerdict::RefusedOffCodeNotReal};
  for (const GateVerdict verdict : all) {
    TEST_ASSERT_TRUE(strcmp(schemaReason(verdict), "unknown_code") != 0);
  }
}

void test_every_refusal_has_a_different_reason() {
  const GateVerdict all[] = {
      GateVerdict::RefusedNoCode,         GateVerdict::RefusedTooFast,
      GateVerdict::RefusedCompressorRest, GateVerdict::RefusedAutomationOn,
      GateVerdict::RefusedBootGrace,      GateVerdict::RefusedPresenceUnknown,
      GateVerdict::RefusedPresenceDegraded, GateVerdict::RefusedRadarError,
      GateVerdict::RefusedOffCodeNotReal};
  const size_t count = sizeof(all) / sizeof(all[0]);
  for (size_t i = 0; i < count; i++) {
    for (size_t j = i + 1; j < count; j++) {
      TEST_ASSERT_TRUE(strcmp(schemaReason(all[i]), schemaReason(all[j])) != 0);
    }
  }
}

void test_the_two_message_level_reasons() {
  TEST_ASSERT_EQUAL_STRING("invalid", kReasonInvalid);
  TEST_ASSERT_EQUAL_STRING("unsupported", kReasonUnsupported);
}

void test_retry_after_is_the_wait_rounded_up_to_whole_seconds() {
  GateDecision decision = {GateVerdict::RefusedCompressorRest, 95000};
  TEST_ASSERT_EQUAL_UINT32(95, retryAfterSeconds(decision));
  decision.waitMs = 94001;
  TEST_ASSERT_EQUAL_UINT32(95, retryAfterSeconds(decision));
  decision.waitMs = 1;
  TEST_ASSERT_EQUAL_UINT32(1, retryAfterSeconds(decision));
  decision.waitMs = 180000;
  TEST_ASSERT_EQUAL_UINT32(180, retryAfterSeconds(decision));
}

void test_retry_after_also_applies_to_too_fast() {
  const GateDecision decision = {GateVerdict::RefusedTooFast, 1500};
  TEST_ASSERT_EQUAL_UINT32(2, retryAfterSeconds(decision));
}

void test_retry_after_is_zero_when_there_is_nothing_to_wait_for() {
  const GateDecision noCode = {GateVerdict::RefusedNoCode, 0};
  const GateDecision sent = {GateVerdict::Send, 0};
  TEST_ASSERT_EQUAL_UINT32(0, retryAfterSeconds(noCode));
  TEST_ASSERT_EQUAL_UINT32(0, retryAfterSeconds(sent));
  // A wait of 0 ms on a wait verdict: nothing to report.
  const GateDecision zero = {GateVerdict::RefusedCompressorRest, 0};
  TEST_ASSERT_EQUAL_UINT32(0, retryAfterSeconds(zero));
}

void test_retry_after_ignores_a_wait_on_a_verdict_that_has_none() {
  const GateDecision decision = {GateVerdict::RefusedBootGrace, 5000};
  TEST_ASSERT_EQUAL_UINT32(0, retryAfterSeconds(decision));
}

void test_retry_after_does_not_overflow_with_the_largest_wait() {
  const GateDecision decision = {GateVerdict::RefusedCompressorRest, UINT32_MAX};
  TEST_ASSERT_EQUAL_UINT32(4294968u, retryAfterSeconds(decision));  // ceil(4294967295 / 1000)
}

void test_ac_source_maps_to_the_schema_ac_source_values() {
  TEST_ASSERT_EQUAL_STRING("button", schemaSource(AcSource::Button));
  TEST_ASSERT_EQUAL_STRING("local", schemaSource(AcSource::Serial));
  TEST_ASSERT_EQUAL_STRING("automation", schemaSource(AcSource::Automation));
  TEST_ASSERT_EQUAL_STRING("app", schemaSource(AcSource::Network));
}

void test_an_unknown_ac_source_has_no_schema_value() {
  TEST_ASSERT_NULL(schemaSource(static_cast<AcSource>(9)));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_every_refusal_maps_to_its_schema_reason);
  RUN_TEST(test_send_has_no_reason);
  RUN_TEST(test_a_verdict_outside_the_list_maps_to_invalid);
  RUN_TEST(test_the_old_unknown_code_reason_is_gone);
  RUN_TEST(test_every_refusal_has_a_different_reason);
  RUN_TEST(test_the_two_message_level_reasons);
  RUN_TEST(test_retry_after_is_the_wait_rounded_up_to_whole_seconds);
  RUN_TEST(test_retry_after_also_applies_to_too_fast);
  RUN_TEST(test_retry_after_is_zero_when_there_is_nothing_to_wait_for);
  RUN_TEST(test_retry_after_ignores_a_wait_on_a_verdict_that_has_none);
  RUN_TEST(test_retry_after_does_not_overflow_with_the_largest_wait);
  RUN_TEST(test_ac_source_maps_to_the_schema_ac_source_values);
  RUN_TEST(test_an_unknown_ac_source_has_no_schema_value);
  return UNITY_END();
}
