// Unit tests of the rules that decide whether a firmware update may start (lib/aura_ota/ota_gate).
// Run on the computer: pio test -e native

#include <stddef.h>
#include <stdint.h>

#include <unity.h>

#include "ota_gate.h"

extern "C" {
void setUp(void) {}
void tearDown(void) {}
}

namespace {

constexpr FirmwareVersion kRunning = {0, 2, 0, false};
constexpr FirmwareVersion kNewer = {0, 3, 0, false};

OtaRequest goodRequest() { return {true, kNewer}; }

OtaContext goodContext() {
  return {kRunning, kNoVersion, false, false, AcPowerState::Off, false};
}

OtaVerdict ask(const OtaRequest &request, const OtaContext &context) {
  OtaGate gate;
  return gate.request(request, context, 1000);
}

void sendWrongProofs(OtaGate &gate, int count, uint32_t nowMs) {
  OtaRequest wrong = goodRequest();
  wrong.proofOk = false;
  for (int i = 0; i < count; i++) {
    TEST_ASSERT_TRUE(gate.request(wrong, goodContext(), nowMs) == OtaVerdict::RefusedProof);
  }
}

}  // namespace

void test_a_good_request_starts() {
  TEST_ASSERT_TRUE(ask(goodRequest(), goodContext()) == OtaVerdict::Start);
}

void test_only_a_newer_release_starts() {
  OtaRequest request = goodRequest();
  request.version = kRunning;
  TEST_ASSERT_TRUE(ask(request, goodContext()) == OtaVerdict::RefusedNotNewer);
  request.version = {0, 1, 9, false};
  TEST_ASSERT_TRUE(ask(request, goodContext()) == OtaVerdict::RefusedNotNewer);
  request.version = {0, 3, 0, true};
  TEST_ASSERT_TRUE(ask(request, goodContext()) == OtaVerdict::RefusedNotNewer);
}

void test_the_release_replaces_its_developer_build() {
  OtaContext context = goodContext();
  context.running = {0, 3, 0, true};
  TEST_ASSERT_TRUE(ask(goodRequest(), context) == OtaVerdict::Start);
}

void test_a_version_that_failed_does_not_start_again() {
  OtaContext context = goodContext();
  context.failed = kNewer;
  TEST_ASSERT_TRUE(ask(goodRequest(), context) == OtaVerdict::RefusedFailedBefore);
  OtaRequest request = goodRequest();
  request.version = {0, 2, 5, false};  // between the running and the failed one
  TEST_ASSERT_TRUE(ask(request, context) == OtaVerdict::RefusedFailedBefore);
  request.version = {0, 3, 1, false};
  TEST_ASSERT_TRUE(ask(request, context) == OtaVerdict::Start);
}

void test_the_ac_must_not_be_on() {
  OtaContext context = goodContext();
  context.acPower = AcPowerState::On;
  TEST_ASSERT_TRUE(ask(goodRequest(), context) == OtaVerdict::RefusedAcOn);
  // Unknown is the normal state after a restart: only a known "on" refuses.
  context.acPower = AcPowerState::Unknown;
  TEST_ASSERT_TRUE(ask(goodRequest(), context) == OtaVerdict::Start);
}

void test_busy_trial_and_ir_refuse() {
  OtaContext context = goodContext();
  context.updateRunning = true;
  TEST_ASSERT_TRUE(ask(goodRequest(), context) == OtaVerdict::RefusedBusy);
  context = goodContext();
  context.onTrial = true;
  TEST_ASSERT_TRUE(ask(goodRequest(), context) == OtaVerdict::RefusedTrial);
  context = goodContext();
  context.irBusy = true;
  TEST_ASSERT_TRUE(ask(goodRequest(), context) == OtaVerdict::RefusedIrBusy);
}

void test_without_the_password_nothing_else_is_told() {
  OtaContext context = goodContext();
  context.updateRunning = true;
  context.acPower = AcPowerState::On;
  OtaRequest request = goodRequest();
  request.proofOk = false;
  request.version = kRunning;
  TEST_ASSERT_TRUE(ask(request, context) == OtaVerdict::RefusedProof);
}

void test_five_wrong_proofs_lock_for_15_minutes() {
  OtaGate gate;
  sendWrongProofs(gate, 5, 1000);
  TEST_ASSERT_EQUAL_UINT32(kOtaLockMs, gate.lockLeftMs(1000));
  TEST_ASSERT_TRUE(gate.request(goodRequest(), goodContext(), 1000) == OtaVerdict::RefusedLocked);
  const uint32_t last = 1000 + kOtaLockMs - 1;
  TEST_ASSERT_EQUAL_UINT32(1, gate.lockLeftMs(last));
  TEST_ASSERT_TRUE(gate.request(goodRequest(), goodContext(), last) == OtaVerdict::RefusedLocked);
  TEST_ASSERT_EQUAL_UINT32(0, gate.lockLeftMs(last + 1));
  TEST_ASSERT_TRUE(gate.request(goodRequest(), goodContext(), last + 1) == OtaVerdict::Start);
}

void test_after_a_lock_there_are_five_tries_again() {
  OtaGate gate;
  sendWrongProofs(gate, 5, 1000);
  const uint32_t after = 1000 + kOtaLockMs;
  sendWrongProofs(gate, 4, after);
  TEST_ASSERT_EQUAL_UINT32(0, gate.lockLeftMs(after));
  sendWrongProofs(gate, 1, after);
  TEST_ASSERT_EQUAL_UINT32(kOtaLockMs, gate.lockLeftMs(after));
}

void test_a_right_proof_starts_the_count_again() {
  OtaGate gate;
  sendWrongProofs(gate, 4, 1000);
  TEST_ASSERT_TRUE(gate.request(goodRequest(), goodContext(), 1000) == OtaVerdict::Start);
  sendWrongProofs(gate, 4, 1000);
  TEST_ASSERT_EQUAL_UINT32(0, gate.lockLeftMs(1000));
}

void test_the_lock_across_the_millis_wrap() {
  OtaGate gate;
  const uint32_t start = 0xFFFFFFFFu - 1000u;
  sendWrongProofs(gate, 5, start);
  TEST_ASSERT_EQUAL_UINT32(kOtaLockMs - 5000u, gate.lockLeftMs(start + 5000u));
  // update() ends the lock for good, also when the time difference is small again later.
  gate.update(start + kOtaLockMs);
  TEST_ASSERT_EQUAL_UINT32(0, gate.lockLeftMs(start + 10u));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_a_good_request_starts);
  RUN_TEST(test_only_a_newer_release_starts);
  RUN_TEST(test_the_release_replaces_its_developer_build);
  RUN_TEST(test_a_version_that_failed_does_not_start_again);
  RUN_TEST(test_the_ac_must_not_be_on);
  RUN_TEST(test_busy_trial_and_ir_refuse);
  RUN_TEST(test_without_the_password_nothing_else_is_told);
  RUN_TEST(test_five_wrong_proofs_lock_for_15_minutes);
  RUN_TEST(test_after_a_lock_there_are_five_tries_again);
  RUN_TEST(test_a_right_proof_starts_the_count_again);
  RUN_TEST(test_the_lock_across_the_millis_wrap);
  return UNITY_END();
}
