// Unit tests of the `config` message parser (lib/aura_net/config_parser). Run on the
// computer: pio test -e native
//
// SCHEMA.md v0.2 section 4.3. This firmware applies three settings: empty_off,
// empty_timeout_s (300 to 7200), and quiet_mode. screen_off_when_dark and schedules
// are known but not in this version: they are ignored and reported as ignored. A wrong
// type or an out-of-range value rejects the WHOLE message, so no half-applied config.

#include <stddef.h>
#include <string.h>

#include <unity.h>

#include "config_parser.h"
#include "reason.h"

extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

ParsedConfig parse(const char *json) { return parseConfig(json, strlen(json)); }

void assertRejected(const ParsedConfig &config, const char *field) {
  TEST_ASSERT_FALSE(config.ok);
  TEST_ASSERT_NOT_NULL(config.reason);
  TEST_ASSERT_EQUAL_STRING(kReasonInvalid, config.reason);
  if (field == nullptr) {
    TEST_ASSERT_NULL(config.badField);
  } else {
    TEST_ASSERT_NOT_NULL(config.badField);
    TEST_ASSERT_EQUAL_STRING(field, config.badField);
  }
}

}  // namespace

void test_the_limits_of_empty_timeout_are_300_and_7200_seconds() {
  TEST_ASSERT_EQUAL_UINT32(300, kConfigEmptyTimeoutMinS);
  TEST_ASSERT_EQUAL_UINT32(7200, kConfigEmptyTimeoutMaxS);
  TEST_ASSERT_EQUAL_UINT32(512, kMaxConfigPayloadBytes);
}

// --- Accepted ----------------------------------------------------------------------

void test_an_empty_config_is_accepted_and_changes_nothing() {
  const ParsedConfig config = parse("{\"v\":1}");
  TEST_ASSERT_TRUE(config.ok);
  TEST_ASSERT_NULL(config.reason);
  TEST_ASSERT_FALSE(config.hasEmptyOff);
  TEST_ASSERT_FALSE(config.hasEmptyTimeout);
  TEST_ASSERT_FALSE(config.hasQuietMode);
  TEST_ASSERT_FALSE(config.ignoredScreenOffWhenDark);
  TEST_ASSERT_FALSE(config.ignoredSchedules);
}

void test_all_three_settings_are_read() {
  const ParsedConfig config =
      parse("{\"v\":1,\"empty_off\":false,\"empty_timeout_s\":900,\"quiet_mode\":true}");
  TEST_ASSERT_TRUE(config.ok);
  TEST_ASSERT_TRUE(config.hasEmptyOff);
  TEST_ASSERT_FALSE(config.emptyOff);
  TEST_ASSERT_TRUE(config.hasEmptyTimeout);
  TEST_ASSERT_EQUAL_UINT32(900, config.emptyTimeoutS);
  TEST_ASSERT_TRUE(config.hasQuietMode);
  TEST_ASSERT_TRUE(config.quietMode);
}

void test_one_setting_alone_is_read_and_the_others_are_absent() {
  const ParsedConfig config = parse("{\"v\":1,\"quiet_mode\":false}");
  TEST_ASSERT_TRUE(config.ok);
  TEST_ASSERT_TRUE(config.hasQuietMode);
  TEST_ASSERT_FALSE(config.quietMode);
  TEST_ASSERT_FALSE(config.hasEmptyOff);
  TEST_ASSERT_FALSE(config.hasEmptyTimeout);
}

void test_empty_off_true_is_read() {
  const ParsedConfig config = parse("{\"v\":1,\"empty_off\":true}");
  TEST_ASSERT_TRUE(config.ok);
  TEST_ASSERT_TRUE(config.hasEmptyOff);
  TEST_ASSERT_TRUE(config.emptyOff);
}

void test_the_timeout_limits_are_accepted() {
  ParsedConfig config = parse("{\"v\":1,\"empty_timeout_s\":300}");
  TEST_ASSERT_TRUE(config.ok);
  TEST_ASSERT_EQUAL_UINT32(300, config.emptyTimeoutS);
  config = parse("{\"v\":1,\"empty_timeout_s\":7200}");
  TEST_ASSERT_TRUE(config.ok);
  TEST_ASSERT_EQUAL_UINT32(7200, config.emptyTimeoutS);
}

void test_the_schema_example_is_accepted_and_the_two_later_fields_are_reported_ignored() {
  const ParsedConfig config = parse(
      "{ \"v\": 1, \"empty_off\": true, \"empty_timeout_s\": 900, \"quiet_mode\": false, "
      "\"screen_off_when_dark\": true, \"schedules\": [ { \"id\": \"s1\", \"days\": [\"mon\", \"tue\"], "
      "\"time\": \"21:00\", \"action\": { \"power\": \"on\", \"mode\": \"cool\", \"setpoint_c\": 25 } } ] }");
  TEST_ASSERT_TRUE(config.ok);
  TEST_ASSERT_TRUE(config.hasEmptyOff);
  TEST_ASSERT_TRUE(config.emptyOff);
  TEST_ASSERT_EQUAL_UINT32(900, config.emptyTimeoutS);
  TEST_ASSERT_FALSE(config.quietMode);
  TEST_ASSERT_TRUE(config.ignoredScreenOffWhenDark);
  TEST_ASSERT_TRUE(config.ignoredSchedules);
}

void test_the_ignored_fields_are_reported_one_by_one() {
  ParsedConfig config = parse("{\"v\":1,\"screen_off_when_dark\":false}");
  TEST_ASSERT_TRUE(config.ok);
  TEST_ASSERT_TRUE(config.ignoredScreenOffWhenDark);
  TEST_ASSERT_FALSE(config.ignoredSchedules);
  config = parse("{\"v\":1,\"schedules\":[]}");
  TEST_ASSERT_TRUE(config.ok);
  TEST_ASSERT_FALSE(config.ignoredScreenOffWhenDark);
  TEST_ASSERT_TRUE(config.ignoredSchedules);
}

void test_an_ignored_field_is_not_checked_for_type() {
  const ParsedConfig config = parse("{\"v\":1,\"screen_off_when_dark\":\"maybe\",\"schedules\":7}");
  TEST_ASSERT_TRUE(config.ok);
  TEST_ASSERT_TRUE(config.ignoredScreenOffWhenDark);
  TEST_ASSERT_TRUE(config.ignoredSchedules);
}

void test_unknown_fields_are_ignored_without_a_report() {
  const ParsedConfig config = parse("{\"v\":1,\"colour\":\"red\",\"quiet_mode\":true}");
  TEST_ASSERT_TRUE(config.ok);
  TEST_ASSERT_TRUE(config.quietMode);
  TEST_ASSERT_FALSE(config.ignoredScreenOffWhenDark);
  TEST_ASSERT_FALSE(config.ignoredSchedules);
}

void test_a_payload_of_exactly_512_bytes_is_accepted() {
  const char *base = "{\"v\":1,\"quiet_mode\":true}";
  char payload[kMaxConfigPayloadBytes + 1];
  memset(payload, ' ', sizeof(payload));
  memcpy(payload, base, strlen(base));
  const ParsedConfig config = parseConfig(payload, kMaxConfigPayloadBytes);
  TEST_ASSERT_TRUE(config.ok);
  TEST_ASSERT_TRUE(config.quietMode);
}

// --- Rejected ----------------------------------------------------------------------

void test_a_payload_of_513_bytes_is_rejected() {
  const char *base = "{\"v\":1,\"quiet_mode\":true}";
  char payload[kMaxConfigPayloadBytes + 2];
  memset(payload, ' ', sizeof(payload));
  memcpy(payload, base, strlen(base));
  assertRejected(parseConfig(payload, kMaxConfigPayloadBytes + 1), nullptr);
}

void test_text_that_is_not_json_is_rejected() {
  assertRejected(parse("not json"), nullptr);
  assertRejected(parseConfig("", 0), nullptr);
  assertRejected(parseConfig(nullptr, 3), nullptr);
}

void test_json_that_is_not_an_object_is_rejected() {
  assertRejected(parse("[1]"), nullptr);
  assertRejected(parse("true"), nullptr);
}

void test_v_must_be_the_number_1() {
  assertRejected(parse("{\"quiet_mode\":true}"), "v");
  assertRejected(parse("{\"v\":2,\"quiet_mode\":true}"), "v");
  assertRejected(parse("{\"v\":\"1\"}"), "v");
}

void test_empty_off_must_be_a_boolean() {
  assertRejected(parse("{\"v\":1,\"empty_off\":1}"), "empty_off");
  assertRejected(parse("{\"v\":1,\"empty_off\":\"true\"}"), "empty_off");
  assertRejected(parse("{\"v\":1,\"empty_off\":null}"), "empty_off");
}

void test_quiet_mode_must_be_a_boolean() {
  assertRejected(parse("{\"v\":1,\"quiet_mode\":0}"), "quiet_mode");
  assertRejected(parse("{\"v\":1,\"quiet_mode\":\"on\"}"), "quiet_mode");
  assertRejected(parse("{\"v\":1,\"quiet_mode\":[]}"), "quiet_mode");
}

void test_empty_timeout_must_be_a_whole_number() {
  assertRejected(parse("{\"v\":1,\"empty_timeout_s\":\"900\"}"), "empty_timeout_s");
  assertRejected(parse("{\"v\":1,\"empty_timeout_s\":900.5}"), "empty_timeout_s");
  assertRejected(parse("{\"v\":1,\"empty_timeout_s\":true}"), "empty_timeout_s");
  assertRejected(parse("{\"v\":1,\"empty_timeout_s\":null}"), "empty_timeout_s");
}

void test_empty_timeout_below_300_is_rejected() {
  assertRejected(parse("{\"v\":1,\"empty_timeout_s\":299}"), "empty_timeout_s");
  assertRejected(parse("{\"v\":1,\"empty_timeout_s\":0}"), "empty_timeout_s");
  assertRejected(parse("{\"v\":1,\"empty_timeout_s\":-900}"), "empty_timeout_s");
}

void test_empty_timeout_above_7200_is_rejected() {
  assertRejected(parse("{\"v\":1,\"empty_timeout_s\":7201}"), "empty_timeout_s");
  assertRejected(parse("{\"v\":1,\"empty_timeout_s\":4294967295}"), "empty_timeout_s");
  assertRejected(parse("{\"v\":1,\"empty_timeout_s\":99999999999}"), "empty_timeout_s");
}

void test_one_bad_field_rejects_the_whole_message_and_names_that_field() {
  // quiet_mode is fine, empty_timeout_s is not: nothing may be applied.
  const ParsedConfig config = parse("{\"v\":1,\"quiet_mode\":true,\"empty_timeout_s\":10}");
  assertRejected(config, "empty_timeout_s");
  TEST_ASSERT_FALSE(config.hasQuietMode);
  TEST_ASSERT_FALSE(config.hasEmptyTimeout);
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_the_limits_of_empty_timeout_are_300_and_7200_seconds);
  RUN_TEST(test_an_empty_config_is_accepted_and_changes_nothing);
  RUN_TEST(test_all_three_settings_are_read);
  RUN_TEST(test_one_setting_alone_is_read_and_the_others_are_absent);
  RUN_TEST(test_empty_off_true_is_read);
  RUN_TEST(test_the_timeout_limits_are_accepted);
  RUN_TEST(test_the_schema_example_is_accepted_and_the_two_later_fields_are_reported_ignored);
  RUN_TEST(test_the_ignored_fields_are_reported_one_by_one);
  RUN_TEST(test_an_ignored_field_is_not_checked_for_type);
  RUN_TEST(test_unknown_fields_are_ignored_without_a_report);
  RUN_TEST(test_a_payload_of_exactly_512_bytes_is_accepted);
  RUN_TEST(test_a_payload_of_513_bytes_is_rejected);
  RUN_TEST(test_text_that_is_not_json_is_rejected);
  RUN_TEST(test_json_that_is_not_an_object_is_rejected);
  RUN_TEST(test_v_must_be_the_number_1);
  RUN_TEST(test_empty_off_must_be_a_boolean);
  RUN_TEST(test_quiet_mode_must_be_a_boolean);
  RUN_TEST(test_empty_timeout_must_be_a_whole_number);
  RUN_TEST(test_empty_timeout_below_300_is_rejected);
  RUN_TEST(test_empty_timeout_above_7200_is_rejected);
  RUN_TEST(test_one_bad_field_rejects_the_whole_message_and_names_that_field);
  return UNITY_END();
}
