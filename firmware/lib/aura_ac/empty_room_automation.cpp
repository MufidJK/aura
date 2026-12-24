#include "empty_room_automation.h"

void EmptyRoomAutomation::presenceChanged(PresenceState newState) {
  if (newState != PresenceState::Empty) {
    inEmptyPeriod_ = false;
    return;
  }
  if (inEmptyPeriod_) return;  // the same period: nothing starts again
  inEmptyPeriod_ = true;
  attemptUsedUp_ = false;
  sawOffThisPeriod_ = false;
}

void EmptyRoomAutomation::observePower(AcPowerState knownPower) {
  if (inEmptyPeriod_ && knownPower == AcPowerState::Off) sawOffThisPeriod_ = true;
}

bool EmptyRoomAutomation::wantsOff(PresenceState presence, AcPowerState knownPower) const {
  return enabled_ && presence == PresenceState::Empty && knownPower != AcPowerState::Off &&
         !attemptUsedUp_ && !sawOffThisPeriod_;
}

void EmptyRoomAutomation::recordAttempt(GateVerdict verdict, uint32_t nowMs) {
  lastVerdict_ = verdict;
  lastAttemptMs_ = nowMs;
  if (attemptCount_ < UINT32_MAX) attemptCount_++;
  if (verdict != GateVerdict::RefusedTooFast) attemptUsedUp_ = true;
}
