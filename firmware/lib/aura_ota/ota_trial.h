// The first 5 minutes of a new firmware, and what the device remembers about an update
// (docs/design/OTA.md section 6). Plain C++ with the time passed in, so it can be unit-tested
// on a computer. Raden agreed to the rules on 27 December 2026 (section 9 of the design).
//
// A crash needs no code here: the bootloader starts the old firmware when the new one restarts
// before it was accepted. The old firmware then finds out why, in resolveOtaBoot().

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "firmware_version.h"

constexpr uint32_t kOtaTrialMs = 5UL * 60000UL;

enum class OtaFailure : uint8_t {
  None = 0,
  NoConnection = 1,
  SensorError = 2,
  Crash = 3,
  PowerCut = 4,  // or any other restart that was not the fault of the firmware
};

// Kept in flash from before the restart into the new firmware.
struct OtaRecord {
  bool pending;                  // `target` was started and has not been accepted
  FirmwareVersion target;        // always a release
  uint8_t sensorErrorsBefore;    // the sensors in error before the update, one bit each
  OtaFailure failure;            // why the new firmware gives up, written just before it does
  FirmwareVersion failed;        // the newest version that failed; kNoVersion: none
};

// Call it before the restart into `target`, then write the record to flash. It forgets the reason
// of an earlier attempt, and keeps the version that failed.
void startOtaRecord(OtaRecord &record, const FirmwareVersion &target, uint8_t sensorErrorsBefore);

enum class TrialVerdict : uint8_t { Running, Accept, GoBack };

class OtaTrial {
 public:
  void begin(uint32_t nowMs, uint8_t sensorErrorsBefore);

  // Call it on every pass of loop() while the trial runs. The answer comes after 5 minutes:
  // Accept when the broker was reached at least once and no sensor is in error that worked
  // before. Otherwise GoBack, with the reason in failure().
  TrialVerdict update(uint32_t nowMs, bool mqttConnected, uint8_t sensorErrors);

  OtaFailure failure() const { return failure_; }

 private:
  uint32_t startMs_ = 0;
  uint8_t errorsBefore_ = 0;
  bool connected_ = false;
  TrialVerdict verdict_ = TrialVerdict::Running;
  OtaFailure failure_ = OtaFailure::None;
};

enum class OtaBoot : uint8_t {
  Normal,    // no update, or it was accepted
  OnTrial,   // this is the new firmware: start OtaTrial
  WentBack,  // this is the old firmware again; the reason is in record.failure
};

// Call it once at boot. `runningOnTrial`: the bootloader still waits for an answer about this
// firmware. `resetWasCrash`: the last restart was a crash or the watchdog. It changes the
// record: write it to flash again if the answer is not OnTrial and `pending` was true.
//
// Only a crash or a broken sensor makes a version "failed". Without a connection or after a
// power cut the same version may be tried again.
OtaBoot resolveOtaBoot(OtaRecord &record, const FirmwareVersion &running, bool runningOnTrial,
                       bool resetWasCrash);

// The stored bytes: the format version, pending, target, sensorErrorsBefore, failure, failed.
// A version is three numbers of 16 bits, low byte first.
constexpr uint8_t kOtaRecordFormat = 1;
constexpr size_t kOtaRecordBytes = 16;

void encodeOtaRecord(const OtaRecord &record, uint8_t (&bytes)[kOtaRecordBytes]);
// false: the bytes are not a record of this format, and `record` is empty.
bool decodeOtaRecord(const uint8_t *bytes, size_t length, OtaRecord &record);
