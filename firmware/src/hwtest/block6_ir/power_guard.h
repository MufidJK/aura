// Compressor protection (PRD SR-01), test version: at least 3 minutes from AC
// off to AC on. Plain C++ with no Arduino or library headers, so it can be
// unit-tested on a computer: the caller passes the time in milliseconds.
//
// This is not the safety gate of ARCHITECTURE.md section 7. It only knows what
// this test sent and heard since boot.

#pragma once

#include <stdint.h>

constexpr uint32_t kCompressorDelayMs = 3UL * 60UL * 1000UL;

// The power state that a code asks the AC for. Unknown: the code is not a
// decoded AC state, or it only toggles the power.
enum class AcPower : uint8_t { Unknown, Off, On };

enum class SendVerdict : uint8_t {
  Allowed,
  AllowedNoOffKnown,  // power ON, but no OFF is known since boot: remind
  AllowedForced,      // power state unknown, the user added "force": warn
  RefusedTooSoon,     // power ON less than 3 minutes after the last OFF
  RefusedUnknown,     // power state unknown, without "force"
};

struct SendCheck {
  SendVerdict verdict;
  uint32_t remainingMs;  // set for RefusedTooSoon only

  bool allowed() const {
    return verdict != SendVerdict::RefusedTooSoon &&
           verdict != SendVerdict::RefusedUnknown;
  }
};

class PowerGuard {
 public:
  // May a code with this power state be sent now? "force" only lets an unknown
  // state through. It never shortens the 3 minutes.
  SendCheck check(AcPower power, bool force, uint32_t nowMs) const;

  // Call for every code that reached the AC: one that AURA sent, or one heard
  // from the original remote. Unknown states change nothing.
  void record(AcPower power, uint32_t nowMs);

  // The last known AC power, and when it was recorded.
  AcPower lastPower() const { return lastPower_; }
  uint32_t lastPowerMs() const { return lastPowerMs_; }

 private:
  AcPower lastPower_ = AcPower::Unknown;
  uint32_t lastPowerMs_ = 0;
  bool offKnown_ = false;
  uint32_t lastOffMs_ = 0;
};
