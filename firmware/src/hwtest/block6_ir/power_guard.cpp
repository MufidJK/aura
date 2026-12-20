#include "power_guard.h"

SendCheck PowerGuard::check(AcPower power, bool force, uint32_t nowMs) const {
  if (power == AcPower::Unknown) {
    return {force ? SendVerdict::AllowedForced : SendVerdict::RefusedUnknown, 0};
  }
  if (power == AcPower::Off) return {SendVerdict::Allowed, 0};

  if (!offKnown_) return {SendVerdict::AllowedNoOffKnown, 0};
  // Unsigned subtraction stays correct when millis() wraps around.
  const uint32_t sinceOffMs = nowMs - lastOffMs_;
  if (sinceOffMs < kCompressorDelayMs) {
    return {SendVerdict::RefusedTooSoon, kCompressorDelayMs - sinceOffMs};
  }
  return {SendVerdict::Allowed, 0};
}

void PowerGuard::record(AcPower power, uint32_t nowMs) {
  if (power == AcPower::Unknown) return;
  // Every OFF restarts the wait, also when AURA already believed the AC was
  // off. The receiver can miss an ON from the remote, so any OFF may be the
  // moment the compressor really stopped.
  if (power == AcPower::Off) {
    offKnown_ = true;
    lastOffMs_ = nowMs;
  }
  lastPower_ = power;
  lastPowerMs_ = nowMs;
}
