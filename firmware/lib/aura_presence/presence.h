// Presence logic: turns what the radar says into the room state Unknown /
// Occupied / Leaving / Empty, with the empty-room timeout. Plain C++ with no
// Arduino or library headers, so it can be unit-tested on a computer. Time is
// passed in as unsigned milliseconds (millis()), and every time difference is an
// unsigned subtraction, so the millis() wrap after 49.7 days does no harm.
//
// This module only DECIDES THE ROOM STATE. It sends no IR, knows nothing about
// the AC, and is not an automation. What the AC does about the state is a later
// change (automation, AC controller, safety gate).
//
// ======================================================================================
// RULES. Proposed, for Raden's review (SR-06). Not merged before Raden approves.
// The same eight rules are in docs/design/ARCHITECTURE.md, section 6.
// ======================================================================================
//
// 1. Target seen = (radar UART fresh AND the UART report has a target) OR the radar OUT
//    pin (GPIO16) is HIGH. Either source saying "someone is here" is enough. A room
//    wrongly "occupied" only keeps the AC running; a room wrongly "empty" turns the AC
//    off on a sleeping person. So every doubt goes towards occupied.
//
// 2. Degraded = the radar UART is not fresh (RadarLink::stale()). Then only the OUT
//    pin counts (a stale UART report is ignored, even one that said "target"). The
//    state machine keeps running, and degraded() is true, so that the later
//    automation change can decide what it may do on a degraded state. This module
//    decides nothing about that (ARCHITECTURE.md section 12, row 13, owner Raden).
//
// 3. Unknown (after begin()): target seen -> Occupied. No target seen for the full
//    timeout since begin() -> Empty. Automation must never act on Unknown (SR-04;
//    enforced in the later change, not here).
//
// 4. Occupied: no target seen -> Leaving at once, with no debounce. Leaving only means
//    "the empty-room timer is running". It is not a decision to turn anything off.
//
// 5. Leaving: target seen -> Occupied. No target seen for the full timeout since the
//    LAST update that saw a target -> Empty. A short radar dropout (a very still
//    sleeper) restarts nothing and empties nothing, as long as a target comes back
//    within the timeout.
//
// 6. Empty: target seen -> Occupied at once, with no debounce (a false "occupied" is
//    the safe direction). Empty never goes back to Leaving.
//
// 7. The timeout is compared with >=: Empty at exactly the timeout, not one
//    millisecond before. Changing the timeout applies to the timer that is already
//    running (a shorter timeout while Leaving can give Empty at the next update).
//    The shortest timeout is 1000 ms.
//
// 8. Default timeout: 15 minutes (PRD FR-08 and SR-06). It is set in the application
//    (src/app/app_config.h), not here.
//
// One more fact, not a rule: update() makes at most ONE state change per call. If an
// update comes very late, Occupied -> Leaving happens first and Leaving -> Empty at
// the next update. The application calls update() on every pass of loop(), so this
// is a few milliseconds at most.
// ======================================================================================

#pragma once

#include <stddef.h>
#include <stdint.h>

enum class PresenceState : uint8_t {
  Unknown = 0,
  Occupied = 1,
  Leaving = 2,
  Empty = 3,
};

// The same words as SCHEMA.md: "unknown", "occupied", "leaving", "empty"; "?" for
// any other value.
const char *presenceStateText(PresenceState state);

// Shortest empty-room timeout. Anything lower is raised to this (rule 7).
constexpr uint32_t kPresenceMinTimeoutMs = 1000;

struct PresenceInput {
  // A radar report arrived within the radar's stale time (RadarLink::stale() is false).
  bool uartFresh;
  // The latest report has a target (RadarReport::hasTarget()). Ignored when !uartFresh.
  bool uartTarget;
  // GPIO16 (the radar OUT pin) reads HIGH.
  bool outHigh;
};

class PresenceTracker {
 public:
  // The timeout is raised to kPresenceMinTimeoutMs if it is lower.
  explicit PresenceTracker(uint32_t emptyTimeoutMs);

  // State Unknown; the timers start at nowMs. The timeout is kept.
  void begin(uint32_t nowMs);

  // Call it on every pass of loop(). Returns true if the state changed.
  bool update(const PresenceInput &input, uint32_t nowMs);

  PresenceState state() const { return state_; }
  // The evidence of the last update (rule 1).
  bool targetSeen() const { return targetSeen_; }
  // The last update had !uartFresh: the OUT pin only (rule 2).
  bool degraded() const { return degraded_; }

  // Milliseconds until the state becomes Empty if no target is seen. More than 0
  // only in Unknown and Leaving, and 0 once the time is up; 0 in Occupied and Empty.
  uint32_t msUntilEmpty(uint32_t nowMs) const;
  // Milliseconds since the last update with a target; since begin() if there was
  // none yet. Wraps after 49.7 days (the application updates far more often).
  uint32_t msSinceTarget(uint32_t nowMs) const { return nowMs - lastTargetMs_; }
  // A target was seen at least once since begin().
  bool everSawTarget() const { return everSawTarget_; }
  // State changes since begin().
  uint32_t changeCount() const { return changeCount_; }

  // Takes effect at the next update(). Minimum kPresenceMinTimeoutMs (rule 7).
  void setEmptyTimeoutMs(uint32_t timeoutMs);
  uint32_t emptyTimeoutMs() const { return emptyTimeoutMs_; }

 private:
  bool timeIsUp(uint32_t nowMs) const { return nowMs - lastTargetMs_ >= emptyTimeoutMs_; }

  PresenceState state_ = PresenceState::Unknown;
  uint32_t emptyTimeoutMs_;
  // The last update with a target; begin() until there is one.
  uint32_t lastTargetMs_ = 0;
  bool targetSeen_ = false;
  bool degraded_ = false;
  bool everSawTarget_ = false;
  uint32_t changeCount_ = 0;
};
