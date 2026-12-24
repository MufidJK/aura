// When to correct the RTC from the time of the SNTP client (PRD FR-19, ARCHITECTURE.md
// section 9). Plain C++ with no Arduino headers, so it can be unit-tested on a
// computer.
//
// The rule (Proposed): the RTC is set from NTP if it is not set, or if it differs
// from NTP by more than kRtcMaxDriftS seconds. An NTP time outside the years that the
// clock accepts (lib/aura_clock/time_command.h) is never used.

#pragma once

#include <stdint.h>

// More than this many seconds of difference is corrected.
constexpr uint32_t kRtcMaxDriftS = 2;

// 2024-01-01 00:00:00 UTC and 2099-12-31 23:59:59 UTC: the years kMinClockYear to
// kMaxClockYear of lib/aura_clock (a test pins this).
constexpr uint32_t kMinPlausibleUtc = 1704067200;
constexpr uint32_t kMaxPlausibleUtc = 4102444799;

enum class RtcCorrection : uint8_t {
  Keep,              // the RTC is right (within kRtcMaxDriftS)
  SetBecauseNotSet,  // the RTC has no valid time
  SetBecauseDrift,   // the RTC is more than kRtcMaxDriftS off
  IgnoreNtpTime,     // the NTP time is not believable: do nothing
};

// rtcUtc is only used when rtcValid is true.
RtcCorrection decideRtcCorrection(bool rtcValid, uint32_t rtcUtc, uint32_t ntpUtc);

// True for the two decisions that write the RTC.
bool rtcCorrectionSetsClock(RtcCorrection correction);

// "keep", "not set", "drift", "implausible", or "?" (for the log line).
const char *rtcCorrectionText(RtcCorrection correction);
