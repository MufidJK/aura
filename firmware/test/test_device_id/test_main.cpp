// Unit tests of the device ID rules (lib/aura_net/device_id). Run on the computer:
// pio test -e native
//
// SCHEMA.md section 1: lowercase a-z, 0-9 and "-", 3 to 24 characters, starts with
// a letter. The ID is part of every MQTT topic, so a wrong character (such as "/",
// "+", "#", or a space) must never get through.

#include <stddef.h>
#include <string.h>

#include <unity.h>

#include "device_id.h"

extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

void test_the_default_id_is_aura_01_and_is_valid() {
  TEST_ASSERT_EQUAL_STRING("aura-01", kDefaultDeviceId);
  TEST_ASSERT_TRUE(isValidDeviceId(kDefaultDeviceId));
}

void test_the_limits_are_3_and_24_characters() {
  TEST_ASSERT_EQUAL_UINT32(3, kDeviceIdMinLength);
  TEST_ASSERT_EQUAL_UINT32(24, kDeviceIdMaxLength);
  TEST_ASSERT_EQUAL_UINT32(25, kDeviceIdBufferSize);
}

void test_a_plain_id_is_valid() {
  TEST_ASSERT_TRUE(isValidDeviceId("room"));
  TEST_ASSERT_TRUE(isValidDeviceId("aura-living-2"));
  TEST_ASSERT_TRUE(isValidDeviceId("a1b"));
}

void test_the_shortest_valid_id_has_3_characters() {
  TEST_ASSERT_TRUE(isValidDeviceId("abc"));
}

void test_an_id_with_2_characters_is_too_short() {
  TEST_ASSERT_FALSE(isValidDeviceId("ab"));
}

void test_an_empty_id_is_invalid() {
  TEST_ASSERT_FALSE(isValidDeviceId(""));
}

void test_a_null_pointer_is_invalid() {
  TEST_ASSERT_FALSE(isValidDeviceId(nullptr));
}

void test_the_longest_valid_id_has_24_characters() {
  TEST_ASSERT_TRUE(isValidDeviceId("abcdefghijklmnopqrstuvwx"));  // 24
}

void test_an_id_with_25_characters_is_too_long() {
  TEST_ASSERT_FALSE(isValidDeviceId("abcdefghijklmnopqrstuvwxy"));  // 25
}

void test_a_very_long_id_is_invalid_without_reading_past_the_limit() {
  char text[200];
  memset(text, 'a', sizeof(text) - 1);
  text[sizeof(text) - 1] = '\0';
  TEST_ASSERT_FALSE(isValidDeviceId(text));
}

void test_an_id_must_start_with_a_letter() {
  TEST_ASSERT_FALSE(isValidDeviceId("1room"));
  TEST_ASSERT_FALSE(isValidDeviceId("-room"));
}

void test_a_hyphen_and_digits_are_allowed_after_the_first_letter() {
  TEST_ASSERT_TRUE(isValidDeviceId("a-1"));
  TEST_ASSERT_TRUE(isValidDeviceId("a--"));
}

void test_uppercase_letters_are_invalid() {
  TEST_ASSERT_FALSE(isValidDeviceId("Aura-01"));
  TEST_ASSERT_FALSE(isValidDeviceId("aurA-01"));
}

void test_characters_that_break_a_topic_are_invalid() {
  TEST_ASSERT_FALSE(isValidDeviceId("aura/01"));
  TEST_ASSERT_FALSE(isValidDeviceId("aura+01"));
  TEST_ASSERT_FALSE(isValidDeviceId("aura#01"));
  TEST_ASSERT_FALSE(isValidDeviceId("aura 01"));
  TEST_ASSERT_FALSE(isValidDeviceId("aura_01"));
  TEST_ASSERT_FALSE(isValidDeviceId("aura.01"));
}

void test_non_ascii_bytes_are_invalid() {
  TEST_ASSERT_FALSE(isValidDeviceId("aura-\xC3\xA9"));
  TEST_ASSERT_FALSE(isValidDeviceId("aura-\x80"));
}

void test_a_control_character_is_invalid() {
  TEST_ASSERT_FALSE(isValidDeviceId("aura\n01"));
  TEST_ASSERT_FALSE(isValidDeviceId("aura\t01"));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_the_default_id_is_aura_01_and_is_valid);
  RUN_TEST(test_the_limits_are_3_and_24_characters);
  RUN_TEST(test_a_plain_id_is_valid);
  RUN_TEST(test_the_shortest_valid_id_has_3_characters);
  RUN_TEST(test_an_id_with_2_characters_is_too_short);
  RUN_TEST(test_an_empty_id_is_invalid);
  RUN_TEST(test_a_null_pointer_is_invalid);
  RUN_TEST(test_the_longest_valid_id_has_24_characters);
  RUN_TEST(test_an_id_with_25_characters_is_too_long);
  RUN_TEST(test_a_very_long_id_is_invalid_without_reading_past_the_limit);
  RUN_TEST(test_an_id_must_start_with_a_letter);
  RUN_TEST(test_a_hyphen_and_digits_are_allowed_after_the_first_letter);
  RUN_TEST(test_uppercase_letters_are_invalid);
  RUN_TEST(test_characters_that_break_a_topic_are_invalid);
  RUN_TEST(test_non_ascii_bytes_are_invalid);
  RUN_TEST(test_a_control_character_is_invalid);
  return UNITY_END();
}
