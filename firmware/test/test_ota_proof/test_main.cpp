// Unit tests of the proof of the update password (lib/aura_ota/ota_proof).
// Run on the computer: pio test -e native

#include <stddef.h>
#include <stdint.h>

#include <unity.h>

#include "ota_proof.h"

extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

bool sameText(const char *a, const char *b) {
  for (; *a != '\0' && *a == *b; a++, b++) {
  }
  return *a == *b;
}

// The bytes 0x00, 0x11, 0x22, ... 0xFF, and the same again.
void fillMac(uint8_t (&mac)[kOtaMacBytes]) {
  for (size_t i = 0; i < kOtaMacBytes; i++) mac[i] = static_cast<uint8_t>((i % 16) * 0x11);
}

constexpr char kProof[] = "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff";

}  // namespace

void test_the_exact_text() {
  char text[64] = {};
  const char expected[] = "aura-ota\naura-01\n0.3.0\nabc";
  TEST_ASSERT_EQUAL_INT(sizeof(expected) - 1,
                        buildOtaProofText(text, sizeof(text), "aura-01", "0.3.0", "abc"));
  TEST_ASSERT_TRUE(sameText(expected, text));
}

void test_a_small_buffer_gives_nothing() {
  char text[64] = {};
  const size_t length = sizeof("aura-ota\naura-01\n0.3.0\nabc") - 1;
  TEST_ASSERT_EQUAL_INT(0, buildOtaProofText(text, length, "aura-01", "0.3.0", "abc"));
  TEST_ASSERT_TRUE(sameText("", text));
  TEST_ASSERT_EQUAL_INT(length, buildOtaProofText(text, length + 1, "aura-01", "0.3.0", "abc"));
  TEST_ASSERT_EQUAL_INT(0, buildOtaProofText(text, 0, "aura-01", "0.3.0", "abc"));
  TEST_ASSERT_EQUAL_INT(0, buildOtaProofText(nullptr, 64, "aura-01", "0.3.0", "abc"));
}

void test_a_missing_part_gives_nothing() {
  char text[64] = {};
  TEST_ASSERT_EQUAL_INT(0, buildOtaProofText(text, sizeof(text), "", "0.3.0", "abc"));
  TEST_ASSERT_EQUAL_INT(0, buildOtaProofText(text, sizeof(text), "aura-01", nullptr, "abc"));
  TEST_ASSERT_EQUAL_INT(0, buildOtaProofText(text, sizeof(text), "aura-01", "0.3.0", ""));
}

void test_the_right_proof_matches() {
  uint8_t mac[kOtaMacBytes] = {};
  fillMac(mac);
  TEST_ASSERT_TRUE(otaProofMatches(kProof, mac));
}

void test_one_wrong_digit_anywhere_does_not_match() {
  uint8_t mac[kOtaMacBytes] = {};
  fillMac(mac);
  char proof[sizeof(kProof)] = {};
  for (size_t i = 0; i < sizeof(kProof); i++) proof[i] = kProof[i];
  for (size_t i = 0; i < sizeof(kProof) - 1; i++) {
    proof[i] = kProof[i] == '7' ? '8' : '7';
    TEST_ASSERT_FALSE(otaProofMatches(proof, mac));
    proof[i] = kProof[i];
  }
  TEST_ASSERT_TRUE(otaProofMatches(proof, mac));
}

void test_another_length_or_capitals_do_not_match() {
  uint8_t mac[kOtaMacBytes] = {};
  fillMac(mac);
  TEST_ASSERT_FALSE(otaProofMatches(nullptr, mac));
  TEST_ASSERT_FALSE(otaProofMatches("", mac));
  TEST_ASSERT_FALSE(otaProofMatches(
      "00112233445566778899aabbccddeeff00112233445566778899aabbccddeef", mac));
  TEST_ASSERT_FALSE(otaProofMatches(
      "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff0", mac));
  TEST_ASSERT_FALSE(otaProofMatches(
      "00112233445566778899AABBCCDDEEFF00112233445566778899AABBCCDDEEFF", mac));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_the_exact_text);
  RUN_TEST(test_a_small_buffer_gives_nothing);
  RUN_TEST(test_a_missing_part_gives_nothing);
  RUN_TEST(test_the_right_proof_matches);
  RUN_TEST(test_one_wrong_digit_anywhere_does_not_match);
  RUN_TEST(test_another_length_or_capitals_do_not_match);
  return UNITY_END();
}
