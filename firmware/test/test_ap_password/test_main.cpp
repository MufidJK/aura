// Unit tests of the setup hotspot password (lib/aura_net/ap_password). Run on the
// computer: pio test -e native
//
// The random 32-bit words are passed in, so the tests control them. On the device
// they come from esp_random(). The password is 10 characters from an alphabet
// without look-alike characters (no 0, O, 1, l, I), because a person types it from
// the OLED.

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <unity.h>

#include "ap_password.h"

extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

constexpr size_t kAlphabetSize = sizeof(kApPasswordAlphabet) - 1;

bool inAlphabet(char c) { return c != '\0' && strchr(kApPasswordAlphabet, c) != nullptr; }

// Ten words that all give the same character: index * 1.
void fillWords(uint32_t *words, uint32_t value) {
  for (size_t i = 0; i < kApPasswordLength; i++) words[i] = value;
}

}  // namespace

// WPA2 needs 8 to 63 characters (WiFiManager also refuses anything else).
static_assert(kApPasswordLength >= 8 && kApPasswordLength <= 63, "not a WPA2 password length");

void test_the_password_has_10_characters_and_the_buffer_has_room_for_the_zero() {
  TEST_ASSERT_EQUAL_UINT32(10, kApPasswordLength);
  TEST_ASSERT_EQUAL_UINT32(11, kApPasswordSize);
}

void test_the_alphabet_has_no_look_alike_characters() {
  const char forbidden[] = {'0', 'O', '1', 'l', 'I'};
  for (const char c : forbidden) {
    TEST_ASSERT_NULL_MESSAGE(strchr(kApPasswordAlphabet, c), "a look-alike character is in the alphabet");
  }
}

void test_the_alphabet_has_57_different_printable_characters() {
  TEST_ASSERT_EQUAL_UINT32(57, kAlphabetSize);
  for (size_t i = 0; i < kAlphabetSize; i++) {
    const char c = kApPasswordAlphabet[i];
    const bool letterOrDigit = (c >= '2' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
    TEST_ASSERT_TRUE(letterOrDigit);
    TEST_ASSERT_NULL(strchr(kApPasswordAlphabet + i + 1, c));  // no repeated character
  }
}

void test_every_alphabet_character_can_be_reached() {
  for (size_t i = 0; i < kAlphabetSize; i++) {
    uint32_t words[kApPasswordLength];
    fillWords(words, static_cast<uint32_t>(i));
    char password[kApPasswordSize];
    TEST_ASSERT_TRUE(makeApPassword(words, kApPasswordLength, password, sizeof(password)));
    TEST_ASSERT_EQUAL_CHAR(kApPasswordAlphabet[i], password[0]);
  }
}

void test_a_word_gives_its_character_modulo_the_alphabet_size() {
  uint32_t words[kApPasswordLength];
  fillWords(words, static_cast<uint32_t>(kAlphabetSize));  // 57 -> index 0
  char password[kApPasswordSize];
  TEST_ASSERT_TRUE(makeApPassword(words, kApPasswordLength, password, sizeof(password)));
  TEST_ASSERT_EQUAL_CHAR(kApPasswordAlphabet[0], password[0]);

  fillWords(words, UINT32_MAX);
  TEST_ASSERT_TRUE(makeApPassword(words, kApPasswordLength, password, sizeof(password)));
  TEST_ASSERT_EQUAL_CHAR(kApPasswordAlphabet[UINT32_MAX % kAlphabetSize], password[9]);
}

void test_each_word_gives_one_character_in_order() {
  uint32_t words[kApPasswordLength];
  for (size_t i = 0; i < kApPasswordLength; i++) words[i] = static_cast<uint32_t>(i);
  char password[kApPasswordSize];
  TEST_ASSERT_TRUE(makeApPassword(words, kApPasswordLength, password, sizeof(password)));
  for (size_t i = 0; i < kApPasswordLength; i++) {
    TEST_ASSERT_EQUAL_CHAR(kApPasswordAlphabet[i], password[i]);
  }
}

void test_the_password_is_terminated_after_10_characters() {
  uint32_t words[kApPasswordLength];
  fillWords(words, 12345);
  char password[kApPasswordSize];
  memset(password, 'x', sizeof(password));
  TEST_ASSERT_TRUE(makeApPassword(words, kApPasswordLength, password, sizeof(password)));
  TEST_ASSERT_EQUAL_UINT32(10, strlen(password));
}

void test_extra_words_are_ignored() {
  uint32_t words[kApPasswordLength + 4];
  for (size_t i = 0; i < kApPasswordLength + 4; i++) words[i] = static_cast<uint32_t>(i * 7);
  char first[kApPasswordSize];
  char second[kApPasswordSize];
  TEST_ASSERT_TRUE(makeApPassword(words, kApPasswordLength, first, sizeof(first)));
  TEST_ASSERT_TRUE(makeApPassword(words, kApPasswordLength + 4, second, sizeof(second)));
  TEST_ASSERT_EQUAL_STRING(first, second);
}

void test_every_character_of_many_passwords_is_in_the_alphabet() {
  // A simple generator stands in for esp_random(): the point is the alphabet.
  uint32_t state = 2463534242u;
  for (int round = 0; round < 200; round++) {
    uint32_t words[kApPasswordLength];
    for (size_t i = 0; i < kApPasswordLength; i++) {
      state ^= state << 13;
      state ^= state >> 17;
      state ^= state << 5;
      words[i] = state;
    }
    char password[kApPasswordSize];
    TEST_ASSERT_TRUE(makeApPassword(words, kApPasswordLength, password, sizeof(password)));
    TEST_ASSERT_EQUAL_UINT32(10, strlen(password));
    for (size_t i = 0; i < kApPasswordLength; i++) TEST_ASSERT_TRUE(inAlphabet(password[i]));
  }
}

void test_different_words_give_a_different_password() {
  uint32_t a[kApPasswordLength];
  uint32_t b[kApPasswordLength];
  for (size_t i = 0; i < kApPasswordLength; i++) {
    a[i] = static_cast<uint32_t>(i);
    b[i] = static_cast<uint32_t>(i + 1);
  }
  char first[kApPasswordSize];
  char second[kApPasswordSize];
  TEST_ASSERT_TRUE(makeApPassword(a, kApPasswordLength, first, sizeof(first)));
  TEST_ASSERT_TRUE(makeApPassword(b, kApPasswordLength, second, sizeof(second)));
  TEST_ASSERT_TRUE(strcmp(first, second) != 0);
}

void test_too_few_words_fail_and_leave_an_empty_string() {
  uint32_t words[kApPasswordLength] = {};
  char password[kApPasswordSize];
  memset(password, 'x', sizeof(password));
  TEST_ASSERT_FALSE(makeApPassword(words, kApPasswordLength - 1, password, sizeof(password)));
  TEST_ASSERT_EQUAL_CHAR('\0', password[0]);
}

void test_a_buffer_that_is_too_small_fails_and_leaves_an_empty_string() {
  uint32_t words[kApPasswordLength] = {};
  char password[kApPasswordLength];  // no room for the zero
  memset(password, 'x', sizeof(password));
  TEST_ASSERT_FALSE(makeApPassword(words, kApPasswordLength, password, sizeof(password)));
  TEST_ASSERT_EQUAL_CHAR('\0', password[0]);
}

void test_null_arguments_fail() {
  uint32_t words[kApPasswordLength] = {};
  char password[kApPasswordSize];
  TEST_ASSERT_FALSE(makeApPassword(nullptr, kApPasswordLength, password, sizeof(password)));
  TEST_ASSERT_FALSE(makeApPassword(words, kApPasswordLength, nullptr, sizeof(password)));
  TEST_ASSERT_FALSE(makeApPassword(words, kApPasswordLength, password, 0));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_the_password_has_10_characters_and_the_buffer_has_room_for_the_zero);
  RUN_TEST(test_the_alphabet_has_no_look_alike_characters);
  RUN_TEST(test_the_alphabet_has_57_different_printable_characters);
  RUN_TEST(test_every_alphabet_character_can_be_reached);
  RUN_TEST(test_a_word_gives_its_character_modulo_the_alphabet_size);
  RUN_TEST(test_each_word_gives_one_character_in_order);
  RUN_TEST(test_the_password_is_terminated_after_10_characters);
  RUN_TEST(test_extra_words_are_ignored);
  RUN_TEST(test_every_character_of_many_passwords_is_in_the_alphabet);
  RUN_TEST(test_different_words_give_a_different_password);
  RUN_TEST(test_too_few_words_fail_and_leave_an_empty_string);
  RUN_TEST(test_a_buffer_that_is_too_small_fails_and_leaves_an_empty_string);
  RUN_TEST(test_null_arguments_fail);
  return UNITY_END();
}
