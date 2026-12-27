// Unit tests of the firmware version (lib/aura_ota/firmware_version).
// Run on the computer: pio test -e native

#include <stddef.h>
#include <stdint.h>

#include <unity.h>

#include "firmware_version.h"

extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

int compareTexts(const char *a, const char *b) {
  FirmwareVersion first = kNoVersion;
  FirmwareVersion second = kNoVersion;
  TEST_ASSERT_TRUE(parseFirmwareVersion(a, first));
  TEST_ASSERT_TRUE(parseFirmwareVersion(b, second));
  return compareVersions(first, second);
}

}  // namespace

void test_a_version_is_read() {
  FirmwareVersion version = kNoVersion;
  TEST_ASSERT_TRUE(parseFirmwareVersion("1.20.999", version));
  TEST_ASSERT_EQUAL_INT(1, version.major);
  TEST_ASSERT_EQUAL_INT(20, version.minor);
  TEST_ASSERT_EQUAL_INT(999, version.patch);
  TEST_ASSERT_FALSE(version.dev);
  TEST_ASSERT_TRUE(parseFirmwareVersion("0.2.0-dev", version));
  TEST_ASSERT_EQUAL_INT(2, version.minor);
  TEST_ASSERT_TRUE(version.dev);
}

void test_other_texts_are_refused_and_change_nothing() {
  FirmwareVersion version = {7, 8, 9, false};
  const char *const wrong[] = {"",       "1",       "1.2",       "1.2.",      "1.2.3.",
                               "1.2.3.4", ".1.2",   "1..2",      "01.2.3",    "1.2.03",
                               "1000.0.0", "-1.2.3", "v1.2.3",   " 1.2.3",    "1.2.3 ",
                               "1.2.3-de", "1.2.3-devx", "1.2.3-DEV", "1.2.3-rc1", "1,2,3"};
  for (const char *text : wrong) TEST_ASSERT_FALSE(parseFirmwareVersion(text, version));
  TEST_ASSERT_FALSE(parseFirmwareVersion(nullptr, version));
  TEST_ASSERT_EQUAL_INT(7, version.major);
  TEST_ASSERT_EQUAL_INT(8, version.minor);
  TEST_ASSERT_EQUAL_INT(9, version.patch);
}

void test_versions_are_compared_as_numbers() {
  TEST_ASSERT_TRUE(compareTexts("0.10.0", "0.9.0") > 0);
  TEST_ASSERT_TRUE(compareTexts("1.0.0", "0.999.999") > 0);
  TEST_ASSERT_TRUE(compareTexts("1.2.3", "1.3.0") < 0);
  TEST_ASSERT_TRUE(compareTexts("1.2.3", "1.2.4") < 0);
  TEST_ASSERT_EQUAL_INT(0, compareTexts("1.2.3", "1.2.3"));
}

void test_a_developer_build_is_older_than_its_release() {
  TEST_ASSERT_TRUE(compareTexts("0.2.0-dev", "0.2.0") < 0);
  TEST_ASSERT_TRUE(compareTexts("0.2.0", "0.2.0-dev") > 0);
  TEST_ASSERT_TRUE(compareTexts("0.2.0-dev", "0.1.9") > 0);
  TEST_ASSERT_EQUAL_INT(0, compareTexts("0.2.0-dev", "0.2.0-dev"));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_a_version_is_read);
  RUN_TEST(test_other_texts_are_refused_and_change_nothing);
  RUN_TEST(test_versions_are_compared_as_numbers);
  RUN_TEST(test_a_developer_build_is_older_than_its_release);
  return UNITY_END();
}
