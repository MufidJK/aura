#include "ota_trial.h"

namespace {

void writeVersion(const FirmwareVersion &version, uint8_t *bytes) {
  const uint16_t numbers[3] = {version.major, version.minor, version.patch};
  for (size_t i = 0; i < 3; i++) {
    bytes[2 * i] = static_cast<uint8_t>(numbers[i] & 0xFFu);
    bytes[2 * i + 1] = static_cast<uint8_t>(numbers[i] >> 8);
  }
}

uint16_t readNumber16(const uint8_t *bytes) {
  return static_cast<uint16_t>(bytes[0] | (bytes[1] << 8));
}

FirmwareVersion readVersion(const uint8_t *bytes) {
  return {readNumber16(bytes), readNumber16(bytes + 2), readNumber16(bytes + 4), false};
}

}  // namespace

void startOtaRecord(OtaRecord &record, const FirmwareVersion &target, uint8_t sensorErrorsBefore) {
  record.pending = true;
  record.target = target;
  record.sensorErrorsBefore = sensorErrorsBefore;
  record.failure = OtaFailure::None;
}

void OtaTrial::begin(uint32_t nowMs, uint8_t sensorErrorsBefore) {
  startMs_ = nowMs;
  errorsBefore_ = sensorErrorsBefore;
  connected_ = false;
  verdict_ = TrialVerdict::Running;
  failure_ = OtaFailure::None;
}

TrialVerdict OtaTrial::update(uint32_t nowMs, bool mqttConnected, uint8_t sensorErrors) {
  if (verdict_ != TrialVerdict::Running) return verdict_;
  if (mqttConnected) connected_ = true;
  if (nowMs - startMs_ < kOtaTrialMs) return verdict_;

  const uint8_t newErrors = static_cast<uint8_t>(sensorErrors & ~errorsBefore_);
  if (newErrors != 0) {
    failure_ = OtaFailure::SensorError;
  } else if (!connected_) {
    failure_ = OtaFailure::NoConnection;
  }
  verdict_ = failure_ == OtaFailure::None ? TrialVerdict::Accept : TrialVerdict::GoBack;
  return verdict_;
}

OtaBoot resolveOtaBoot(OtaRecord &record, const FirmwareVersion &running, bool runningOnTrial,
                       bool resetWasCrash) {
  if (!record.pending) return OtaBoot::Normal;
  if (compareVersions(running, record.target) == 0) {
    if (runningOnTrial) return OtaBoot::OnTrial;
    record.pending = false;
    record.failure = OtaFailure::None;
    return OtaBoot::Normal;
  }

  record.pending = false;
  if (record.failure == OtaFailure::None) {
    record.failure = resetWasCrash ? OtaFailure::Crash : OtaFailure::PowerCut;
  }
  const bool itsFault =
      record.failure == OtaFailure::Crash || record.failure == OtaFailure::SensorError;
  if (itsFault && compareVersions(record.target, record.failed) > 0) record.failed = record.target;
  return OtaBoot::WentBack;
}

void encodeOtaRecord(const OtaRecord &record, uint8_t (&bytes)[kOtaRecordBytes]) {
  bytes[0] = kOtaRecordFormat;
  bytes[1] = record.pending ? 1 : 0;
  writeVersion(record.target, bytes + 2);
  bytes[8] = record.sensorErrorsBefore;
  bytes[9] = static_cast<uint8_t>(record.failure);
  writeVersion(record.failed, bytes + 10);
}

bool decodeOtaRecord(const uint8_t *bytes, size_t length, OtaRecord &record) {
  record = OtaRecord();
  if (bytes == nullptr || length != kOtaRecordBytes || bytes[0] != kOtaRecordFormat) return false;
  if (bytes[1] > 1 || bytes[9] > static_cast<uint8_t>(OtaFailure::PowerCut)) return false;
  record.pending = bytes[1] == 1;
  record.target = readVersion(bytes + 2);
  record.sensorErrorsBefore = bytes[8];
  record.failure = static_cast<OtaFailure>(bytes[9]);
  record.failed = readVersion(bytes + 10);
  return true;
}
