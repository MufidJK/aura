// Unit tests of the `cmd` message parser (lib/aura_net/command_parser). Run on the
// computer: pio test -e native
//
// SCHEMA.md v0.3 section 4.1. The parser decides only whether a message is a
// command this firmware may act on, and which one. It never talks to the AC: every
// accepted ac_set still goes through the safety gate. A rejected message carries a
// reason string, and its `id` when one could be read, so that the answer can be
// matched by the sender.

#include <stddef.h>
#include <string.h>

#include <unity.h>

#include "command_parser.h"
#include "reason.h"

extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

ParsedCommand parse(const char *json) { return parseCommand(json, strlen(json)); }

void assertRejected(const ParsedCommand &command, const char *reason) {
  TEST_ASSERT_FALSE(command.ok);
  TEST_ASSERT_NOT_NULL(command.reason);
  TEST_ASSERT_EQUAL_STRING(reason, command.reason);
}

}  // namespace

// --- Accepted commands ----------------------------------------------------------

void test_the_limits_are_512_bytes_of_payload_and_32_of_id() {
  TEST_ASSERT_EQUAL_UINT32(512, kMaxCommandPayloadBytes);
  TEST_ASSERT_EQUAL_UINT32(32, kMaxCommandIdLength);
}

void test_ac_set_power_on_is_accepted() {
  const ParsedCommand command = parse("{\"v\":1,\"id\":\"c-7f3a\",\"type\":\"ac_set\",\"power\":\"on\"}");
  TEST_ASSERT_TRUE(command.ok);
  TEST_ASSERT_NULL(command.reason);
  TEST_ASSERT_TRUE(command.hasId);
  TEST_ASSERT_EQUAL_STRING("c-7f3a", command.id);
  TEST_ASSERT_TRUE(command.type == CommandType::AcSet);
  TEST_ASSERT_TRUE(command.powerOn);
}

void test_ac_set_power_off_is_accepted() {
  const ParsedCommand command = parse("{\"v\":1,\"id\":\"x1\",\"type\":\"ac_set\",\"power\":\"off\"}");
  TEST_ASSERT_TRUE(command.ok);
  TEST_ASSERT_TRUE(command.type == CommandType::AcSet);
  TEST_ASSERT_FALSE(command.powerOn);
}

void test_ping_is_accepted() {
  const ParsedCommand command = parse("{\"v\":1,\"id\":\"p1\",\"type\":\"ping\"}");
  TEST_ASSERT_TRUE(command.ok);
  TEST_ASSERT_TRUE(command.type == CommandType::Ping);
  TEST_ASSERT_EQUAL_STRING("p1", command.id);
}

void test_radar_live_is_accepted() {
  const ParsedCommand command = parse("{ \"v\": 1, \"id\": \"c-7f3a\", \"type\": \"radar_live\" }");
  TEST_ASSERT_TRUE(command.ok);
  TEST_ASSERT_NULL(command.reason);
  TEST_ASSERT_TRUE(command.hasId);
  TEST_ASSERT_EQUAL_STRING("c-7f3a", command.id);
  TEST_ASSERT_TRUE(command.type == CommandType::RadarLive);
  TEST_ASSERT_FALSE(command.powerOn);
}

void test_radar_live_ignores_every_other_field() {
  // Also the fields of an ac_set: they mean nothing here, and never reach the AC.
  const ParsedCommand command =
      parse("{\"v\":1,\"id\":\"r1\",\"type\":\"radar_live\",\"power\":\"on\",\"mode\":\"cool\","
            "\"setpoint_c\":24,\"fan\":null,\"seconds\":3600}");
  TEST_ASSERT_TRUE(command.ok);
  TEST_ASSERT_NULL(command.reason);
  TEST_ASSERT_TRUE(command.type == CommandType::RadarLive);
  TEST_ASSERT_FALSE(command.powerOn);
}

void test_key_order_does_not_matter() {
  const ParsedCommand command = parse("{\"power\":\"off\",\"type\":\"ac_set\",\"id\":\"k\",\"v\":1}");
  TEST_ASSERT_TRUE(command.ok);
  TEST_ASSERT_FALSE(command.powerOn);
}

void test_unknown_extra_fields_are_ignored() {
  const ParsedCommand command =
      parse("{\"v\":1,\"id\":\"e\",\"type\":\"ping\",\"note\":\"hello\",\"n\":[1,2]}");
  TEST_ASSERT_TRUE(command.ok);
}

void test_an_id_of_exactly_32_characters_is_accepted() {
  const char *json = "{\"v\":1,\"id\":\"abcdefghijklmnopqrstuvwxyz012345\",\"type\":\"ping\"}";
  const ParsedCommand command = parse(json);
  TEST_ASSERT_TRUE(command.ok);
  TEST_ASSERT_EQUAL_UINT32(32, strlen(command.id));
  TEST_ASSERT_EQUAL_STRING("abcdefghijklmnopqrstuvwxyz012345", command.id);
}

void test_a_payload_of_exactly_512_bytes_is_accepted() {
  const char *base = "{\"v\":1,\"id\":\"big\",\"type\":\"ping\"}";
  char payload[kMaxCommandPayloadBytes + 1];
  memset(payload, ' ', sizeof(payload));
  memcpy(payload, base, strlen(base));
  const ParsedCommand command = parseCommand(payload, kMaxCommandPayloadBytes);
  TEST_ASSERT_TRUE(command.ok);
}

void test_the_input_does_not_need_a_terminating_zero() {
  const char exact[] = {'{', '"', 'v', '"', ':', '1', ',', '"', 'i', 'd', '"', ':', '"', 'a', '"',
                        ',', '"', 't', 'y', 'p', 'e', '"', ':', '"', 'p', 'i', 'n', 'g', '"', '}',
                        'X', 'X'};  // two bytes after the object that are not part of the message
  const ParsedCommand command = parseCommand(exact, 30);
  TEST_ASSERT_TRUE(command.ok);
}

// --- Rejected: not a valid message ----------------------------------------------

void test_text_that_is_not_json_is_invalid() {
  assertRejected(parse("hello"), kReasonInvalid);
  TEST_ASSERT_FALSE(parse("hello").hasId);
}

void test_an_empty_payload_is_invalid() {
  assertRejected(parseCommand("", 0), kReasonInvalid);
}

void test_a_null_payload_is_invalid() {
  assertRejected(parseCommand(nullptr, 5), kReasonInvalid);
}

void test_json_cut_in_the_middle_is_invalid() {
  assertRejected(parse("{\"v\":1,\"id\":\"a\",\"type\":\"pi"), kReasonInvalid);
}

void test_json_that_is_not_an_object_is_invalid() {
  assertRejected(parse("[1,2,3]"), kReasonInvalid);
  assertRejected(parse("\"ping\""), kReasonInvalid);
  assertRejected(parse("42"), kReasonInvalid);
  assertRejected(parse("null"), kReasonInvalid);
}

void test_a_payload_of_513_bytes_is_invalid_even_if_it_is_valid_json() {
  const char *base = "{\"v\":1,\"id\":\"big\",\"type\":\"ping\"}";
  char payload[kMaxCommandPayloadBytes + 2];
  memset(payload, ' ', sizeof(payload));
  memcpy(payload, base, strlen(base));
  const ParsedCommand command = parseCommand(payload, kMaxCommandPayloadBytes + 1);
  assertRejected(command, kReasonInvalid);
  // Too long: it is not read at all, so there is no id to answer to.
  TEST_ASSERT_FALSE(command.hasId);
}

void test_a_very_long_payload_is_invalid() {
  static char payload[5000];
  memset(payload, 'a', sizeof(payload));
  assertRejected(parseCommand(payload, sizeof(payload)), kReasonInvalid);
}

void test_v_must_be_the_number_1() {
  assertRejected(parse("{\"v\":2,\"id\":\"a\",\"type\":\"ping\"}"), kReasonInvalid);
  assertRejected(parse("{\"v\":0,\"id\":\"a\",\"type\":\"ping\"}"), kReasonInvalid);
  assertRejected(parse("{\"v\":\"1\",\"id\":\"a\",\"type\":\"ping\"}"), kReasonInvalid);
  assertRejected(parse("{\"v\":1.5,\"id\":\"a\",\"type\":\"ping\"}"), kReasonInvalid);
  assertRejected(parse("{\"v\":null,\"id\":\"a\",\"type\":\"ping\"}"), kReasonInvalid);
  assertRejected(parse("{\"id\":\"a\",\"type\":\"ping\"}"), kReasonInvalid);
}

void test_a_wrong_v_still_gives_the_id_so_the_sender_gets_an_answer() {
  const ParsedCommand command = parse("{\"v\":2,\"id\":\"keep-me\",\"type\":\"ping\"}");
  TEST_ASSERT_TRUE(command.hasId);
  TEST_ASSERT_EQUAL_STRING("keep-me", command.id);
}

void test_a_missing_id_is_invalid_and_has_no_id() {
  const ParsedCommand command = parse("{\"v\":1,\"type\":\"ping\"}");
  assertRejected(command, kReasonInvalid);
  TEST_ASSERT_FALSE(command.hasId);
}

void test_radar_live_without_an_id_is_invalid_and_has_no_id() {
  const ParsedCommand command = parse("{\"v\":1,\"type\":\"radar_live\"}");
  assertRejected(command, kReasonInvalid);
  TEST_ASSERT_FALSE(command.hasId);
}

void test_radar_live_with_a_wrong_v_is_invalid_and_keeps_the_id() {
  const ParsedCommand command = parse("{\"v\":2,\"id\":\"r1\",\"type\":\"radar_live\"}");
  assertRejected(command, kReasonInvalid);
  TEST_ASSERT_TRUE(command.hasId);
  TEST_ASSERT_EQUAL_STRING("r1", command.id);
  assertRejected(parse("{\"id\":\"r1\",\"type\":\"radar_live\"}"), kReasonInvalid);
}

void test_an_id_that_is_not_a_string_is_invalid() {
  assertRejected(parse("{\"v\":1,\"id\":7,\"type\":\"ping\"}"), kReasonInvalid);
  assertRejected(parse("{\"v\":1,\"id\":null,\"type\":\"ping\"}"), kReasonInvalid);
  assertRejected(parse("{\"v\":1,\"id\":{},\"type\":\"ping\"}"), kReasonInvalid);
  TEST_ASSERT_FALSE(parse("{\"v\":1,\"id\":7,\"type\":\"ping\"}").hasId);
}

void test_an_empty_id_is_invalid() {
  const ParsedCommand command = parse("{\"v\":1,\"id\":\"\",\"type\":\"ping\"}");
  assertRejected(command, kReasonInvalid);
  TEST_ASSERT_FALSE(command.hasId);
}

void test_an_id_of_33_characters_is_invalid_and_has_no_id() {
  const char *json = "{\"v\":1,\"id\":\"abcdefghijklmnopqrstuvwxyz0123456\",\"type\":\"ping\"}";
  const ParsedCommand command = parse(json);
  assertRejected(command, kReasonInvalid);
  TEST_ASSERT_FALSE(command.hasId);
  TEST_ASSERT_EQUAL_CHAR('\0', command.id[0]);
}

void test_a_missing_or_wrong_type_is_invalid() {
  assertRejected(parse("{\"v\":1,\"id\":\"a\"}"), kReasonInvalid);
  assertRejected(parse("{\"v\":1,\"id\":\"a\",\"type\":5}"), kReasonInvalid);
  assertRejected(parse("{\"v\":1,\"id\":\"a\",\"type\":null}"), kReasonInvalid);
  // The id was readable, so the sender can still be answered.
  TEST_ASSERT_TRUE(parse("{\"v\":1,\"id\":\"a\"}").hasId);
}

void test_an_unknown_type_is_invalid() {
  const ParsedCommand command = parse("{\"v\":1,\"id\":\"a\",\"type\":\"reboot\"}");
  assertRejected(command, kReasonInvalid);
  TEST_ASSERT_TRUE(command.hasId);
}

void test_type_is_case_sensitive() {
  assertRejected(parse("{\"v\":1,\"id\":\"a\",\"type\":\"PING\"}"), kReasonInvalid);
}

// --- Rejected: ac_set -----------------------------------------------------------

void test_ac_set_without_power_is_invalid() {
  assertRejected(parse("{\"v\":1,\"id\":\"a\",\"type\":\"ac_set\"}"), kReasonInvalid);
}

void test_ac_set_with_power_that_is_not_on_or_off_is_invalid() {
  assertRejected(parse("{\"v\":1,\"id\":\"a\",\"type\":\"ac_set\",\"power\":\"toggle\"}"), kReasonInvalid);
  assertRejected(parse("{\"v\":1,\"id\":\"a\",\"type\":\"ac_set\",\"power\":\"ON\"}"), kReasonInvalid);
  assertRejected(parse("{\"v\":1,\"id\":\"a\",\"type\":\"ac_set\",\"power\":true}"), kReasonInvalid);
  assertRejected(parse("{\"v\":1,\"id\":\"a\",\"type\":\"ac_set\",\"power\":1}"), kReasonInvalid);
  assertRejected(parse("{\"v\":1,\"id\":\"a\",\"type\":\"ac_set\",\"power\":null}"), kReasonInvalid);
  assertRejected(parse("{\"v\":1,\"id\":\"a\",\"type\":\"ac_set\",\"power\":\"\"}"), kReasonInvalid);
}

void test_ac_set_with_mode_is_unsupported() {
  const ParsedCommand command =
      parse("{\"v\":1,\"id\":\"a\",\"type\":\"ac_set\",\"power\":\"on\",\"mode\":\"cool\"}");
  assertRejected(command, kReasonUnsupported);
  TEST_ASSERT_TRUE(command.hasId);
}

void test_ac_set_with_setpoint_is_unsupported() {
  assertRejected(parse("{\"v\":1,\"id\":\"a\",\"type\":\"ac_set\",\"power\":\"on\",\"setpoint_c\":24}"),
                 kReasonUnsupported);
}

void test_ac_set_with_fan_is_unsupported() {
  assertRejected(parse("{\"v\":1,\"id\":\"a\",\"type\":\"ac_set\",\"power\":\"off\",\"fan\":\"auto\"}"),
                 kReasonUnsupported);
}

void test_the_schema_example_command_is_unsupported_in_this_version() {
  assertRejected(parse("{ \"v\": 1, \"id\": \"c-7f3a\", \"type\": \"ac_set\", \"power\": \"on\", "
                       "\"mode\": \"cool\", \"setpoint_c\": 24, \"fan\": \"auto\" }"),
                 kReasonUnsupported);
}

void test_mode_setpoint_or_fan_present_with_null_is_still_unsupported() {
  assertRejected(parse("{\"v\":1,\"id\":\"a\",\"type\":\"ac_set\",\"power\":\"on\",\"mode\":null}"),
                 kReasonUnsupported);
  assertRejected(parse("{\"v\":1,\"id\":\"a\",\"type\":\"ac_set\",\"power\":\"on\",\"setpoint_c\":null}"),
                 kReasonUnsupported);
  assertRejected(parse("{\"v\":1,\"id\":\"a\",\"type\":\"ac_set\",\"power\":\"on\",\"fan\":null}"),
                 kReasonUnsupported);
}

void test_ac_set_with_only_mode_and_no_power_is_invalid() {
  // The missing power is checked first (SCHEMA v0.3 order).
  assertRejected(parse("{\"v\":1,\"id\":\"a\",\"type\":\"ac_set\",\"mode\":\"cool\"}"), kReasonInvalid);
}

// --- Rejected: types that exist in the schema but not in this version ----------

void test_ir_send_is_unsupported() {
  const ParsedCommand command =
      parse("{\"v\":1,\"id\":\"a\",\"type\":\"ir_send\",\"code_name\":\"tv_power\"}");
  assertRejected(command, kReasonUnsupported);
  TEST_ASSERT_TRUE(command.hasId);
}

void test_ir_learn_is_unsupported() {
  assertRejected(parse("{\"v\":1,\"id\":\"a\",\"type\":\"ir_learn\",\"code_name\":\"tv_power\"}"),
                 kReasonUnsupported);
}

void test_raw_ir_timings_are_never_accepted() {
  // No type carries raw timings: they are just an unknown field of an ac_set or a ping.
  const ParsedCommand command =
      parse("{\"v\":1,\"id\":\"a\",\"type\":\"ir_send\",\"raw\":[9000,4500,560]}");
  TEST_ASSERT_FALSE(command.ok);
}

// --- A rejected command is never "ok" ---------------------------------------------

void test_a_rejected_command_has_a_reason_and_an_accepted_one_does_not() {
  const char *rejected[] = {"nope", "{}", "{\"v\":1}", "[]"};
  for (const char *json : rejected) {
    const ParsedCommand command = parse(json);
    TEST_ASSERT_FALSE(command.ok);
    TEST_ASSERT_NOT_NULL(command.reason);
  }
  TEST_ASSERT_NULL(parse("{\"v\":1,\"id\":\"a\",\"type\":\"ping\"}").reason);
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_the_limits_are_512_bytes_of_payload_and_32_of_id);
  RUN_TEST(test_ac_set_power_on_is_accepted);
  RUN_TEST(test_ac_set_power_off_is_accepted);
  RUN_TEST(test_ping_is_accepted);
  RUN_TEST(test_radar_live_is_accepted);
  RUN_TEST(test_radar_live_ignores_every_other_field);
  RUN_TEST(test_key_order_does_not_matter);
  RUN_TEST(test_unknown_extra_fields_are_ignored);
  RUN_TEST(test_an_id_of_exactly_32_characters_is_accepted);
  RUN_TEST(test_a_payload_of_exactly_512_bytes_is_accepted);
  RUN_TEST(test_the_input_does_not_need_a_terminating_zero);
  RUN_TEST(test_text_that_is_not_json_is_invalid);
  RUN_TEST(test_an_empty_payload_is_invalid);
  RUN_TEST(test_a_null_payload_is_invalid);
  RUN_TEST(test_json_cut_in_the_middle_is_invalid);
  RUN_TEST(test_json_that_is_not_an_object_is_invalid);
  RUN_TEST(test_a_payload_of_513_bytes_is_invalid_even_if_it_is_valid_json);
  RUN_TEST(test_a_very_long_payload_is_invalid);
  RUN_TEST(test_v_must_be_the_number_1);
  RUN_TEST(test_a_wrong_v_still_gives_the_id_so_the_sender_gets_an_answer);
  RUN_TEST(test_a_missing_id_is_invalid_and_has_no_id);
  RUN_TEST(test_radar_live_without_an_id_is_invalid_and_has_no_id);
  RUN_TEST(test_radar_live_with_a_wrong_v_is_invalid_and_keeps_the_id);
  RUN_TEST(test_an_id_that_is_not_a_string_is_invalid);
  RUN_TEST(test_an_empty_id_is_invalid);
  RUN_TEST(test_an_id_of_33_characters_is_invalid_and_has_no_id);
  RUN_TEST(test_a_missing_or_wrong_type_is_invalid);
  RUN_TEST(test_an_unknown_type_is_invalid);
  RUN_TEST(test_type_is_case_sensitive);
  RUN_TEST(test_ac_set_without_power_is_invalid);
  RUN_TEST(test_ac_set_with_power_that_is_not_on_or_off_is_invalid);
  RUN_TEST(test_ac_set_with_mode_is_unsupported);
  RUN_TEST(test_ac_set_with_setpoint_is_unsupported);
  RUN_TEST(test_ac_set_with_fan_is_unsupported);
  RUN_TEST(test_the_schema_example_command_is_unsupported_in_this_version);
  RUN_TEST(test_mode_setpoint_or_fan_present_with_null_is_still_unsupported);
  RUN_TEST(test_ac_set_with_only_mode_and_no_power_is_invalid);
  RUN_TEST(test_ir_send_is_unsupported);
  RUN_TEST(test_ir_learn_is_unsupported);
  RUN_TEST(test_raw_ir_timings_are_never_accepted);
  RUN_TEST(test_a_rejected_command_has_a_reason_and_an_accepted_one_does_not);
  return UNITY_END();
}
