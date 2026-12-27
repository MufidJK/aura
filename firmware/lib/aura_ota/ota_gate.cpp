#include "ota_gate.h"

void OtaGate::update(uint32_t nowMs) {
  if (!locked_ || nowMs - lockedMs_ < kOtaLockMs) return;
  locked_ = false;
  wrongProofs_ = 0;
}

uint32_t OtaGate::lockLeftMs(uint32_t nowMs) const {
  if (!locked_ || nowMs - lockedMs_ >= kOtaLockMs) return 0;
  return kOtaLockMs - (nowMs - lockedMs_);
}

OtaVerdict OtaGate::request(const OtaRequest &request, const OtaContext &context, uint32_t nowMs) {
  update(nowMs);
  if (locked_) return OtaVerdict::RefusedLocked;
  if (!request.proofOk) {
    wrongProofs_++;
    if (wrongProofs_ >= kOtaMaxWrongProofs) {
      locked_ = true;
      lockedMs_ = nowMs;
    }
    return OtaVerdict::RefusedProof;
  }
  wrongProofs_ = 0;

  if (context.updateRunning) return OtaVerdict::RefusedBusy;
  if (context.onTrial) return OtaVerdict::RefusedTrial;
  if (request.version.dev || compareVersions(request.version, context.running) <= 0) {
    return OtaVerdict::RefusedNotNewer;
  }
  if (compareVersions(request.version, context.failed) <= 0) return OtaVerdict::RefusedFailedBefore;
  if (context.acPower == AcPowerState::On) return OtaVerdict::RefusedAcOn;
  if (context.irBusy) return OtaVerdict::RefusedIrBusy;
  return OtaVerdict::Start;
}
