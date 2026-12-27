// Decides whether a firmware update may start (docs/design/OTA.md sections 4 and 5). Plain C++
// with the time passed in, so it can be unit-tested on a computer. Raden agreed to the rules on
// 27 December 2026 (section 9 of the design).
//
// It never touches the AC, and the safety gate of the AC does not know about it.
//
// The rules, in this order:
//   1. after 5 wrong proofs in a row nothing is accepted for 15 minutes
//   2. the proof of the update password must be right (SR-11)
//   3. one update at a time, and none while the running firmware is still on trial
//   4. only a release that is newer than the running firmware
//   5. and newer than the last version that failed its trial. Older ones are refused too, so
//      that an old command cannot bring back an earlier version that failed
//   6. not while the AC is known to be on
//   7. not while an IR code is being learned or sent
// The password comes first, so that somebody without it learns nothing about the device.

#pragma once

#include <stdint.h>

#include "ac_types.h"
#include "firmware_version.h"

constexpr uint8_t kOtaMaxWrongProofs = 5;
constexpr uint32_t kOtaLockMs = 15UL * 60000UL;

enum class OtaVerdict : uint8_t {
  Start,
  RefusedLocked,
  RefusedProof,
  RefusedBusy,
  RefusedTrial,
  RefusedNotNewer,
  RefusedFailedBefore,
  RefusedAcOn,
  RefusedIrBusy,
};

struct OtaRequest {
  bool proofOk;  // ota_proof.h
  FirmwareVersion version;
};

// What the gate needs to know about the device at the moment of a request.
struct OtaContext {
  FirmwareVersion running;
  FirmwareVersion failed;  // kNoVersion: none
  bool updateRunning;
  bool onTrial;
  AcPowerState acPower;
  bool irBusy;
};

class OtaGate {
 public:
  // Call it on every pass of loop(), so that a lock ends for good and cannot start again when
  // the unsigned time difference wraps after 49.7 days.
  void update(uint32_t nowMs);

  // Counts wrong proofs, so call it once for each request.
  OtaVerdict request(const OtaRequest &request, const OtaContext &context, uint32_t nowMs);

  // 0: not locked.
  uint32_t lockLeftMs(uint32_t nowMs) const;

 private:
  uint8_t wrongProofs_ = 0;
  bool locked_ = false;
  uint32_t lockedMs_ = 0;
};
