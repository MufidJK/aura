// Records the room temperature of one AC session, for the cooling forecast (PRD FR-21). Plain
// C++ with the time passed in, so it can be unit-tested on a computer.
//
// It only watches: it never asks for an AC command and decides nothing about the AC.
//
// The rules are those the forecast was tested with (ai/cooling/src/cooling/sessions.py):
//   - a session starts when the AC turns on after at least 30 minutes of known "off".
//     An unknown AC state is not "off"
//   - a pause of at most 15 minutes is part of the session
//   - more than 2 missing temperatures in a row end the session there
//   - a session shorter than 30 minutes is not kept
// It ends after 90 minutes, or when the AC state becomes unknown. A session that runs while
// the device restarts is lost.

#pragma once

#include <stdint.h>

#include "ac_types.h"
#include "cooling_history.h"

constexpr uint32_t kCoolingStepMs = kCoolingStepMinutes * 60000UL;
constexpr uint32_t kCoolingOffBeforeMs = 30UL * 60000UL;
constexpr uint32_t kCoolingMaxPauseMs = 15UL * 60000UL;
constexpr size_t kCoolingMaxMissing = 2;
constexpr size_t kCoolingMinPoints = 7;  // 0 to 30 minutes

class CoolingRecorder {
 public:
  // Call it often, at least every few seconds. tempOk false: there is no temperature that may
  // be used now, and tempTenthsC is ignored. True when a session has ended that is worth
  // keeping: it is then in `finished`, which is otherwise not touched.
  bool update(uint32_t nowMs, AcPowerState power, bool tempOk, int16_t tempTenthsC,
              CoolingSession &finished);

  // A session is being recorded, and how long ago its AC turned on.
  bool running() const { return running_; }
  uint32_t runningMs(uint32_t nowMs) const { return running_ ? nowMs - onMs_ : 0; }

 private:
  void start(uint32_t nowMs);
  void sample(uint32_t nowMs, bool tempOk, int16_t tempTenthsC);
  // Ends the session. Temperatures after endMs do not belong to it.
  bool finish(uint32_t endMs, CoolingSession &finished);

  bool off_ = false;      // the AC is known to be off, since offMs_
  bool offLong_ = false;  // for long enough. Kept as a flag, so the millis() wrap cannot undo it
  uint32_t offMs_ = 0;

  bool running_ = false;
  uint32_t onMs_ = 0;
  size_t next_ = 0;  // the next temperature to take
  CoolingSession session_ = {};
};
