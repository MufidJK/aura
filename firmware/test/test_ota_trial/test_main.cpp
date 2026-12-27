// Unit tests of the trial of a new firmware and of what the device remembers about an update
// (lib/aura_ota/ota_trial). Run on the computer: pio test -e native

#include <stddef.h>
#include <stdint.h>

#include <unity.h>

#include "ota_trial.h"

extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

constexpr FirmwareVersion kOld = {0, 2, 0, false};
constexpr FirmwareVersion kNew = {0, 3, 0, false};

OtaRecord startedRecord() {
  OtaRecord record = {};
  startOtaRecord(record, kNew, 0);
  return record;
}

bool sameVersion(const FirmwareVersion &a, const FirmwareVersion &b) {
  return compareVersions(a, b) == 0;
}

}  // namespace

void test_the_answer_comes_after_five_minutes() {
  OtaTrial trial;
  trial.begin(1000, 0);
  TEST_ASSERT_TRUE(trial.update(1000, true, 0) == TrialVerdict::Running);
  TEST_ASSERT_TRUE(trial.update(1000 + kOtaTrialMs - 1, true, 0) == TrialVerdict::Running);
  TEST_ASSERT_TRUE(trial.update(1000 + kOtaTrialMs, true, 0) == TrialVerdict::Accept);
  TEST_ASSERT_TRUE(trial.failure() == OtaFailure::None);
}

void test_one_connection_during_the_trial_is_enough() {
  OtaTrial trial;
  trial.begin(0, 0);
  trial.update(60000, true, 0);
  TEST_ASSERT_TRUE(trial.update(kOtaTrialMs, false, 0) == TrialVerdict::Accept);
}

void test_without_a_connection_it_goes_back() {
  OtaTrial trial;
  trial.begin(0, 0);
  TEST_ASSERT_TRUE(trial.update(kOtaTrialMs, false, 0) == TrialVerdict::GoBack);
  TEST_ASSERT_TRUE(trial.failure() == OtaFailure::NoConnection);
}

void test_a_sensor_that_worked_before_must_still_work() {
  OtaTrial trial;
  trial.begin(0, 0x01);
  TEST_ASSERT_TRUE(trial.update(kOtaTrialMs, true, 0x03) == TrialVerdict::GoBack);
  TEST_ASSERT_TRUE(trial.failure() == OtaFailure::SensorError);
  // An error from before the update is not the fault of the new firmware.
  trial.begin(0, 0x01);
  TEST_ASSERT_TRUE(trial.update(kOtaTrialMs, true, 0x01) == TrialVerdict::Accept);
}

void test_a_sensor_may_recover_during_the_trial() {
  OtaTrial trial;
  trial.begin(0, 0);
  TEST_ASSERT_TRUE(trial.update(1000, true, 0x04) == TrialVerdict::Running);
  TEST_ASSERT_TRUE(trial.update(kOtaTrialMs, true, 0) == TrialVerdict::Accept);
}

void test_a_broken_sensor_counts_more_than_no_connection() {
  OtaTrial trial;
  trial.begin(0, 0);
  trial.update(kOtaTrialMs, false, 0x01);
  TEST_ASSERT_TRUE(trial.failure() == OtaFailure::SensorError);
}

void test_the_answer_does_not_change_later() {
  OtaTrial trial;
  trial.begin(0, 0);
  trial.update(kOtaTrialMs, true, 0);
  TEST_ASSERT_TRUE(trial.update(kOtaTrialMs + 1000, true, 0xFF) == TrialVerdict::Accept);
}

void test_the_trial_across_the_millis_wrap() {
  OtaTrial trial;
  const uint32_t start = 0xFFFFFFFFu - 1000u;
  trial.begin(start, 0);
  TEST_ASSERT_TRUE(trial.update(start + 500u, true, 0) == TrialVerdict::Running);
  TEST_ASSERT_TRUE(trial.update(start + kOtaTrialMs - 1u, true, 0) == TrialVerdict::Running);
  TEST_ASSERT_TRUE(trial.update(start + kOtaTrialMs, true, 0) == TrialVerdict::Accept);
}

void test_a_boot_without_an_update_is_normal() {
  OtaRecord record = {};
  TEST_ASSERT_TRUE(resolveOtaBoot(record, kOld, false, true) == OtaBoot::Normal);
  TEST_ASSERT_TRUE(sameVersion(kNoVersion, record.failed));
}

void test_the_first_boot_of_the_new_firmware_is_a_trial() {
  OtaRecord record = startedRecord();
  TEST_ASSERT_TRUE(resolveOtaBoot(record, kNew, true, false) == OtaBoot::OnTrial);
  TEST_ASSERT_TRUE(record.pending);
}

void test_an_accepted_firmware_is_no_longer_pending() {
  OtaRecord record = startedRecord();
  TEST_ASSERT_TRUE(resolveOtaBoot(record, kNew, false, false) == OtaBoot::Normal);
  TEST_ASSERT_FALSE(record.pending);
  TEST_ASSERT_TRUE(record.failure == OtaFailure::None);
}

void test_a_crash_makes_the_version_failed() {
  OtaRecord record = startedRecord();
  TEST_ASSERT_TRUE(resolveOtaBoot(record, kOld, false, true) == OtaBoot::WentBack);
  TEST_ASSERT_FALSE(record.pending);
  TEST_ASSERT_TRUE(record.failure == OtaFailure::Crash);
  TEST_ASSERT_TRUE(sameVersion(kNew, record.failed));
  // Only the first boot after it tells that the device went back.
  TEST_ASSERT_TRUE(resolveOtaBoot(record, kOld, false, false) == OtaBoot::Normal);
}

void test_a_broken_sensor_makes_the_version_failed() {
  OtaRecord record = startedRecord();
  record.failure = OtaFailure::SensorError;
  TEST_ASSERT_TRUE(resolveOtaBoot(record, kOld, false, false) == OtaBoot::WentBack);
  TEST_ASSERT_TRUE(record.failure == OtaFailure::SensorError);
  TEST_ASSERT_TRUE(sameVersion(kNew, record.failed));
}

void test_a_power_cut_or_no_connection_can_be_tried_again() {
  OtaRecord record = startedRecord();
  TEST_ASSERT_TRUE(resolveOtaBoot(record, kOld, false, false) == OtaBoot::WentBack);
  TEST_ASSERT_TRUE(record.failure == OtaFailure::PowerCut);
  TEST_ASSERT_TRUE(sameVersion(kNoVersion, record.failed));

  record = startedRecord();
  record.failure = OtaFailure::NoConnection;
  TEST_ASSERT_TRUE(resolveOtaBoot(record, kOld, false, false) == OtaBoot::WentBack);
  TEST_ASSERT_TRUE(record.failure == OtaFailure::NoConnection);
  TEST_ASSERT_TRUE(sameVersion(kNoVersion, record.failed));
}

void test_a_new_attempt_forgets_the_old_reason_only() {
  OtaRecord record = startedRecord();
  record.failure = OtaFailure::NoConnection;
  record.failed = {0, 2, 5, false};
  resolveOtaBoot(record, kOld, false, false);
  startOtaRecord(record, kNew, 0x02);
  TEST_ASSERT_TRUE(record.failure == OtaFailure::None);
  TEST_ASSERT_EQUAL_INT(0x02, record.sensorErrorsBefore);
  TEST_ASSERT_TRUE(sameVersion({0, 2, 5, false}, record.failed));
  // So a crash of the second attempt is a crash, and not "no connection".
  resolveOtaBoot(record, kOld, false, true);
  TEST_ASSERT_TRUE(record.failure == OtaFailure::Crash);
  TEST_ASSERT_TRUE(sameVersion(kNew, record.failed));
}

void test_the_exact_bytes() {
  OtaRecord record = {};
  record.pending = true;
  record.target = {1, 2, 300, false};
  record.sensorErrorsBefore = 5;
  record.failure = OtaFailure::Crash;
  record.failed = {1, 1, 9, false};
  uint8_t bytes[kOtaRecordBytes] = {};
  encodeOtaRecord(record, bytes);
  const uint8_t expected[kOtaRecordBytes] = {1, 1, 1, 0, 2, 0, 0x2C, 1, 5, 3, 1, 0, 1, 0, 9, 0};
  for (size_t i = 0; i < kOtaRecordBytes; i++) TEST_ASSERT_EQUAL_INT(expected[i], bytes[i]);
}

void test_bytes_and_back() {
  OtaRecord record = startedRecord();
  record.sensorErrorsBefore = 0x81;
  record.failure = OtaFailure::PowerCut;
  record.failed = {999, 998, 997, false};
  uint8_t bytes[kOtaRecordBytes] = {};
  encodeOtaRecord(record, bytes);
  OtaRecord back = {};
  TEST_ASSERT_TRUE(decodeOtaRecord(bytes, sizeof(bytes), back));
  TEST_ASSERT_TRUE(back.pending);
  TEST_ASSERT_TRUE(sameVersion(record.target, back.target));
  TEST_ASSERT_EQUAL_INT(0x81, back.sensorErrorsBefore);
  TEST_ASSERT_TRUE(back.failure == OtaFailure::PowerCut);
  TEST_ASSERT_TRUE(sameVersion(record.failed, back.failed));
}

void test_other_bytes_are_refused_and_give_an_empty_record() {
  uint8_t bytes[kOtaRecordBytes] = {};
  encodeOtaRecord(startedRecord(), bytes);
  OtaRecord back = startedRecord();
  TEST_ASSERT_FALSE(decodeOtaRecord(bytes, kOtaRecordBytes - 1, back));
  TEST_ASSERT_FALSE(back.pending);
  TEST_ASSERT_FALSE(decodeOtaRecord(bytes, 0, back));
  TEST_ASSERT_FALSE(decodeOtaRecord(nullptr, kOtaRecordBytes, back));
  bytes[0] = 2;  // another format
  TEST_ASSERT_FALSE(decodeOtaRecord(bytes, kOtaRecordBytes, back));
  bytes[0] = kOtaRecordFormat;
  bytes[1] = 2;
  TEST_ASSERT_FALSE(decodeOtaRecord(bytes, kOtaRecordBytes, back));
  bytes[1] = 1;
  bytes[9] = 5;  // not a reason
  TEST_ASSERT_FALSE(decodeOtaRecord(bytes, kOtaRecordBytes, back));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_the_answer_comes_after_five_minutes);
  RUN_TEST(test_one_connection_during_the_trial_is_enough);
  RUN_TEST(test_without_a_connection_it_goes_back);
  RUN_TEST(test_a_sensor_that_worked_before_must_still_work);
  RUN_TEST(test_a_sensor_may_recover_during_the_trial);
  RUN_TEST(test_a_broken_sensor_counts_more_than_no_connection);
  RUN_TEST(test_the_answer_does_not_change_later);
  RUN_TEST(test_the_trial_across_the_millis_wrap);
  RUN_TEST(test_a_boot_without_an_update_is_normal);
  RUN_TEST(test_the_first_boot_of_the_new_firmware_is_a_trial);
  RUN_TEST(test_an_accepted_firmware_is_no_longer_pending);
  RUN_TEST(test_a_crash_makes_the_version_failed);
  RUN_TEST(test_a_broken_sensor_makes_the_version_failed);
  RUN_TEST(test_a_power_cut_or_no_connection_can_be_tried_again);
  RUN_TEST(test_a_new_attempt_forgets_the_old_reason_only);
  RUN_TEST(test_the_exact_bytes);
  RUN_TEST(test_bytes_and_back);
  RUN_TEST(test_other_bytes_are_refused_and_give_an_empty_record);
  return UNITY_END();
}
