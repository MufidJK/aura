#include "presence.h"

const char *presenceStateText(PresenceState state) {
  switch (state) {
    case PresenceState::Unknown:  return "unknown";
    case PresenceState::Occupied: return "occupied";
    case PresenceState::Leaving:  return "leaving";
    case PresenceState::Empty:    return "empty";
  }
  return "?";
}

PresenceTracker::PresenceTracker(uint32_t emptyTimeoutMs) { setEmptyTimeoutMs(emptyTimeoutMs); }

void PresenceTracker::setEmptyTimeoutMs(uint32_t timeoutMs) {
  emptyTimeoutMs_ = timeoutMs < kPresenceMinTimeoutMs ? kPresenceMinTimeoutMs : timeoutMs;
}

void PresenceTracker::begin(uint32_t nowMs) {
  state_ = PresenceState::Unknown;
  lastTargetMs_ = nowMs;
  targetSeen_ = false;
  degraded_ = false;
  everSawTarget_ = false;
  changeCount_ = 0;
}

bool PresenceTracker::update(const PresenceInput &input, uint32_t nowMs) {
  // Rule 1: either source is enough. Rule 2: a stale UART report is ignored.
  targetSeen_ = (input.uartFresh && input.uartTarget) || input.outHigh;
  degraded_ = !input.uartFresh;
  if (targetSeen_) {
    lastTargetMs_ = nowMs;
    everSawTarget_ = true;
  }

  PresenceState next = state_;
  switch (state_) {
    case PresenceState::Unknown:  // rule 3
      if (targetSeen_) {
        next = PresenceState::Occupied;
      } else if (timeIsUp(nowMs)) {
        next = PresenceState::Empty;
      }
      break;
    case PresenceState::Occupied:  // rule 4
      if (!targetSeen_) next = PresenceState::Leaving;
      break;
    case PresenceState::Leaving:  // rule 5
      if (targetSeen_) {
        next = PresenceState::Occupied;
      } else if (timeIsUp(nowMs)) {
        next = PresenceState::Empty;
      }
      break;
    case PresenceState::Empty:  // rule 6
      if (targetSeen_) next = PresenceState::Occupied;
      break;
  }

  if (next == state_) return false;
  state_ = next;
  changeCount_++;
  return true;
}

uint32_t PresenceTracker::msUntilEmpty(uint32_t nowMs) const {
  if (state_ != PresenceState::Unknown && state_ != PresenceState::Leaving) return 0;
  const uint32_t elapsed = nowMs - lastTargetMs_;
  return elapsed >= emptyTimeoutMs_ ? 0 : emptyTimeoutMs_ - elapsed;
}
