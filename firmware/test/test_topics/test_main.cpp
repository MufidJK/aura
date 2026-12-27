// Unit tests of the MQTT topic tree (lib/aura_net/topics). Run on the computer:
// pio test -e native
//
// SCHEMA.md section 2: eleven topics under aura/<device_id>/, each with a QoS and a
// retain setting. Topics are built into a buffer of the caller, with no heap.

#include <stddef.h>
#include <string.h>

#include <unity.h>

#include "topics.h"

extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

// The expected topic, built by hand from the SCHEMA table.
void assertTopic(Topic topic, const char *deviceId, const char *expected) {
  char buffer[kTopicBufferSize];
  TEST_ASSERT_TRUE(buildTopic(topic, deviceId, buffer, sizeof(buffer)));
  TEST_ASSERT_EQUAL_STRING(expected, buffer);
}

}  // namespace

void test_all_eleven_topics_of_the_schema() {
  assertTopic(Topic::Status, "aura-01", "aura/aura-01/status");
  assertTopic(Topic::Telemetry, "aura-01", "aura/aura-01/telemetry");
  assertTopic(Topic::State, "aura-01", "aura/aura-01/state");
  assertTopic(Topic::Event, "aura-01", "aura/aura-01/event");
  assertTopic(Topic::Cmd, "aura-01", "aura/aura-01/cmd");
  assertTopic(Topic::CmdResult, "aura-01", "aura/aura-01/cmd/result");
  assertTopic(Topic::Config, "aura-01", "aura/aura-01/config");
  assertTopic(Topic::ConfigCurrent, "aura-01", "aura/aura-01/config/current");
  assertTopic(Topic::RadarLive, "aura-01", "aura/aura-01/radar/live");
  assertTopic(Topic::RadarSetup, "aura-01", "aura/aura-01/radar/setup");
  assertTopic(Topic::Cooling, "aura-01", "aura/aura-01/cooling");
}

void test_the_device_id_is_part_of_the_topic() {
  assertTopic(Topic::State, "bedroom-2", "aura/bedroom-2/state");
}

void test_the_longest_topic_fits_the_documented_buffer() {
  // 24-character ID and the longest suffix, "/config/current".
  char buffer[kTopicBufferSize];
  TEST_ASSERT_TRUE(buildTopic(Topic::ConfigCurrent, "abcdefghijklmnopqrstuvwx", buffer,
                              sizeof(buffer)));
  TEST_ASSERT_EQUAL_STRING("aura/abcdefghijklmnopqrstuvwx/config/current", buffer);
  TEST_ASSERT_TRUE(strlen(buffer) < kTopicBufferSize);
}

void test_the_radar_topics_with_the_longest_device_id_fit_the_documented_buffer() {
  assertTopic(Topic::RadarLive, "abcdefghijklmnopqrstuvwx",
              "aura/abcdefghijklmnopqrstuvwx/radar/live");
  assertTopic(Topic::RadarSetup, "abcdefghijklmnopqrstuvwx",
              "aura/abcdefghijklmnopqrstuvwx/radar/setup");
}

void test_an_exactly_fitting_buffer_works() {
  const char *expected = "aura/aura-01/status";
  char buffer[20];  // 19 characters and the terminating zero
  TEST_ASSERT_EQUAL_UINT32(19, strlen(expected));
  TEST_ASSERT_TRUE(buildTopic(Topic::Status, "aura-01", buffer, sizeof(buffer)));
  TEST_ASSERT_EQUAL_STRING(expected, buffer);
}

void test_a_buffer_one_byte_too_small_fails_and_stays_terminated() {
  char buffer[19];  // one byte short
  memset(buffer, 'x', sizeof(buffer));
  TEST_ASSERT_FALSE(buildTopic(Topic::Status, "aura-01", buffer, sizeof(buffer)));
  TEST_ASSERT_EQUAL_CHAR('\0', buffer[0]);
}

void test_a_zero_size_buffer_fails_without_writing() {
  char buffer[4] = {'a', 'b', 'c', 'd'};
  TEST_ASSERT_FALSE(buildTopic(Topic::Status, "aura-01", buffer, 0));
  TEST_ASSERT_EQUAL_CHAR('a', buffer[0]);
}

void test_a_null_buffer_fails() {
  TEST_ASSERT_FALSE(buildTopic(Topic::Status, "aura-01", nullptr, 48));
}

void test_an_invalid_device_id_gives_no_topic() {
  char buffer[kTopicBufferSize];
  TEST_ASSERT_FALSE(buildTopic(Topic::Status, "Bad ID", buffer, sizeof(buffer)));
  TEST_ASSERT_EQUAL_CHAR('\0', buffer[0]);
  TEST_ASSERT_FALSE(buildTopic(Topic::Status, "a/b", buffer, sizeof(buffer)));
  TEST_ASSERT_FALSE(buildTopic(Topic::Status, "", buffer, sizeof(buffer)));
  TEST_ASSERT_FALSE(buildTopic(Topic::Status, nullptr, buffer, sizeof(buffer)));
}

void test_an_unknown_topic_value_gives_no_topic() {
  char buffer[kTopicBufferSize];
  TEST_ASSERT_FALSE(buildTopic(Topic::Count, "aura-01", buffer, sizeof(buffer)));
  TEST_ASSERT_FALSE(buildTopic(static_cast<Topic>(77), "aura-01", buffer, sizeof(buffer)));
}

// SCHEMA.md section 2, the table: QoS and retain of each topic.
void test_qos_of_each_topic_follows_the_schema_table() {
  TEST_ASSERT_EQUAL_INT(1, topicQos(Topic::Status));
  TEST_ASSERT_EQUAL_INT(0, topicQos(Topic::Telemetry));
  TEST_ASSERT_EQUAL_INT(1, topicQos(Topic::State));
  TEST_ASSERT_EQUAL_INT(1, topicQos(Topic::Event));
  TEST_ASSERT_EQUAL_INT(1, topicQos(Topic::Cmd));
  TEST_ASSERT_EQUAL_INT(1, topicQos(Topic::CmdResult));
  TEST_ASSERT_EQUAL_INT(1, topicQos(Topic::Config));
  TEST_ASSERT_EQUAL_INT(1, topicQos(Topic::ConfigCurrent));
  TEST_ASSERT_EQUAL_INT(0, topicQos(Topic::RadarLive));
  TEST_ASSERT_EQUAL_INT(1, topicQos(Topic::RadarSetup));
  TEST_ASSERT_EQUAL_INT(1, topicQos(Topic::Cooling));
}

void test_retain_of_each_topic_follows_the_schema_table() {
  TEST_ASSERT_TRUE(topicRetained(Topic::Status));
  TEST_ASSERT_FALSE(topicRetained(Topic::Telemetry));
  TEST_ASSERT_TRUE(topicRetained(Topic::State));
  TEST_ASSERT_FALSE(topicRetained(Topic::Event));
  TEST_ASSERT_FALSE(topicRetained(Topic::Cmd));
  TEST_ASSERT_FALSE(topicRetained(Topic::CmdResult));
  TEST_ASSERT_TRUE(topicRetained(Topic::Config));
  TEST_ASSERT_TRUE(topicRetained(Topic::ConfigCurrent));
  TEST_ASSERT_FALSE(topicRetained(Topic::RadarLive));
  TEST_ASSERT_TRUE(topicRetained(Topic::RadarSetup));
  TEST_ASSERT_TRUE(topicRetained(Topic::Cooling));
}

void test_incoming_cmd_and_config_are_recognised() {
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(Topic::Cmd),
                          static_cast<uint8_t>(incomingTopic("aura/aura-01/cmd", "aura-01")));
  TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(Topic::Config),
                          static_cast<uint8_t>(incomingTopic("aura/aura-01/config", "aura-01")));
}

void test_other_topics_are_not_incoming_commands() {
  const uint8_t none = static_cast<uint8_t>(Topic::Count);
  // The device's own outgoing topics, including the two that start like cmd and config.
  TEST_ASSERT_EQUAL_UINT8(none, static_cast<uint8_t>(incomingTopic("aura/aura-01/cmd/result", "aura-01")));
  TEST_ASSERT_EQUAL_UINT8(none, static_cast<uint8_t>(incomingTopic("aura/aura-01/config/current", "aura-01")));
  TEST_ASSERT_EQUAL_UINT8(none, static_cast<uint8_t>(incomingTopic("aura/aura-01/state", "aura-01")));
  TEST_ASSERT_EQUAL_UINT8(none, static_cast<uint8_t>(incomingTopic("aura/aura-01/radar/live", "aura-01")));
  TEST_ASSERT_EQUAL_UINT8(none, static_cast<uint8_t>(incomingTopic("aura/aura-01/radar/setup", "aura-01")));
  TEST_ASSERT_EQUAL_UINT8(none, static_cast<uint8_t>(incomingTopic("aura/aura-01/cooling", "aura-01")));
}

void test_a_topic_of_another_device_is_not_accepted() {
  const uint8_t none = static_cast<uint8_t>(Topic::Count);
  TEST_ASSERT_EQUAL_UINT8(none, static_cast<uint8_t>(incomingTopic("aura/aura-02/cmd", "aura-01")));
  TEST_ASSERT_EQUAL_UINT8(none, static_cast<uint8_t>(incomingTopic("aura/aura-011/cmd", "aura-01")));
  TEST_ASSERT_EQUAL_UINT8(none, static_cast<uint8_t>(incomingTopic("xaura/aura-01/cmd", "aura-01")));
  TEST_ASSERT_EQUAL_UINT8(none, static_cast<uint8_t>(incomingTopic("aura/aura-01/cmd/", "aura-01")));
}

void test_incoming_topic_with_bad_input_is_not_accepted() {
  const uint8_t none = static_cast<uint8_t>(Topic::Count);
  TEST_ASSERT_EQUAL_UINT8(none, static_cast<uint8_t>(incomingTopic(nullptr, "aura-01")));
  TEST_ASSERT_EQUAL_UINT8(none, static_cast<uint8_t>(incomingTopic("aura/aura-01/cmd", nullptr)));
  TEST_ASSERT_EQUAL_UINT8(none, static_cast<uint8_t>(incomingTopic("aura/aura-01/cmd", "BAD")));
  TEST_ASSERT_EQUAL_UINT8(none, static_cast<uint8_t>(incomingTopic("", "aura-01")));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_all_eleven_topics_of_the_schema);
  RUN_TEST(test_the_device_id_is_part_of_the_topic);
  RUN_TEST(test_the_longest_topic_fits_the_documented_buffer);
  RUN_TEST(test_the_radar_topics_with_the_longest_device_id_fit_the_documented_buffer);
  RUN_TEST(test_an_exactly_fitting_buffer_works);
  RUN_TEST(test_a_buffer_one_byte_too_small_fails_and_stays_terminated);
  RUN_TEST(test_a_zero_size_buffer_fails_without_writing);
  RUN_TEST(test_a_null_buffer_fails);
  RUN_TEST(test_an_invalid_device_id_gives_no_topic);
  RUN_TEST(test_an_unknown_topic_value_gives_no_topic);
  RUN_TEST(test_qos_of_each_topic_follows_the_schema_table);
  RUN_TEST(test_retain_of_each_topic_follows_the_schema_table);
  RUN_TEST(test_incoming_cmd_and_config_are_recognised);
  RUN_TEST(test_other_topics_are_not_incoming_commands);
  RUN_TEST(test_a_topic_of_another_device_is_not_accepted);
  RUN_TEST(test_incoming_topic_with_bad_input_is_not_accepted);
  return UNITY_END();
}
