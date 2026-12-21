#include "clock_sync.h"

RtcCorrection decideRtcCorrection(bool rtcValid, uint32_t rtcUtc, uint32_t ntpUtc) {
  if (ntpUtc < kMinPlausibleUtc || ntpUtc > kMaxPlausibleUtc) return RtcCorrection::IgnoreNtpTime;
  if (!rtcValid) return RtcCorrection::SetBecauseNotSet;
  // The larger minus the smaller: no wrap-around, whatever the two values are.
  const uint32_t difference = rtcUtc > ntpUtc ? rtcUtc - ntpUtc : ntpUtc - rtcUtc;
  return difference > kRtcMaxDriftS ? RtcCorrection::SetBecauseDrift : RtcCorrection::Keep;
}

bool rtcCorrectionSetsClock(RtcCorrection correction) {
  return correction == RtcCorrection::SetBecauseNotSet ||
         correction == RtcCorrection::SetBecauseDrift;
}

const char *rtcCorrectionText(RtcCorrection correction) {
  switch (correction) {
    case RtcCorrection::Keep:             return "keep";
    case RtcCorrection::SetBecauseNotSet: return "not set";
    case RtcCorrection::SetBecauseDrift:  return "drift";
    case RtcCorrection::IgnoreNtpTime:    return "implausible";
  }
  return "?";
}
