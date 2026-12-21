// Empty-room automation (PRD FR-08): says when the AC should be turned OFF because
// the room is empty. Plain C++ with no Arduino or library headers, so it can be
// unit-tested on a computer.
//
// This module only SAYS WHEN IT WANTS an OFF. It sends nothing and decides nothing
// about the AC: the application asks the safety gate (lib/aura_ac/safety_gate.h),
// which may refuse, and reports the verdict back here. How long the room must be
// empty is the presence logic's job (lib/aura_presence): this module reacts to the
// state Empty, not to a timer of its own. It never turns the AC on.
//
// ======================================================================================
// RULES. Proposed, for Raden's review. Not merged before Raden approves.
// ======================================================================================
//
// 1. It wants an OFF only when it is enabled, the room is Empty, and the known AC
//    power is not Off. An AC in an unknown state gets one OFF: sending OFF to an AC
//    that is already off does no harm for a real OFF code, and the gate (rule 5)
//    lets automation send only real OFF codes.
//
// 2. At most one attempt per Empty period (SR-03). After an attempt, whatever the
//    verdict, it does not ask again until the room has left Empty and come back. The
//    only exception is RefusedTooFast: that one does not use the attempt up, and it
//    may ask again on a later pass.
//
// 3. Respect the person. If the AC was seen Off during this Empty period, and a
//    person then turns it on with the original remote while the room still reads
//    Empty (the radar may be wrong), it does not turn the AC off again in this Empty
//    period. The same holds when the attempt is already used up (rule 2).
// ======================================================================================

#pragma once

#include <stdint.h>

#include "ac_types.h"
#include "presence.h"
#include "safety_gate.h"

class EmptyRoomAutomation {
 public:
  // The "auto on/off" command. Enabled by default.
  void setEnabled(bool enabled) { enabled_ = enabled; }
  bool enabled() const { return enabled_; }

  // Call on every presence change (also to Empty), with the new state.
  void presenceChanged(PresenceState newState);

  // Call on every loop pass, before wantsOff(), with the known AC power. It only
  // remembers that the AC was Off during the current Empty period (rule 3).
  void observePower(AcPowerState knownPower);

  // Call on every loop pass. True when the automation wants to ask the gate for OFF now.
  bool wantsOff(PresenceState presence, AcPowerState knownPower) const;

  // Call after asking the gate, with its verdict.
  void recordAttempt(GateVerdict verdict, uint32_t nowMs);

  // For the status: the last attempt (any verdict), and how many there were.
  bool hasAttempt() const { return attemptCount_ > 0; }
  GateVerdict lastVerdict() const { return lastVerdict_; }
  uint32_t lastAttemptMs() const { return lastAttemptMs_; }
  uint32_t attemptCount() const { return attemptCount_; }

 private:
  bool enabled_ = true;
  bool inEmptyPeriod_ = false;
  bool attemptUsedUp_ = false;  // this Empty period (rule 2)
  bool sawOffThisPeriod_ = false;  // this Empty period (rule 3)
  GateVerdict lastVerdict_ = GateVerdict::Send;
  uint32_t lastAttemptMs_ = 0;
  uint32_t attemptCount_ = 0;
};
