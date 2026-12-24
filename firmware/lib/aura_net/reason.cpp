#include "reason.h"

const char *schemaReason(GateVerdict verdict) {
  switch (verdict) {
    case GateVerdict::Send:                    return nullptr;
    case GateVerdict::RefusedNoCode:           return "no_code";
    case GateVerdict::RefusedTooFast:          return "too_fast";
    case GateVerdict::RefusedCompressorRest:   return "compressor_wait";
    case GateVerdict::RefusedAutomationOn:     return "automation_on";
    case GateVerdict::RefusedBootGrace:        return "boot_grace";
    case GateVerdict::RefusedPresenceUnknown:  return "presence_unknown";
    case GateVerdict::RefusedPresenceDegraded: return "presence_degraded";
    case GateVerdict::RefusedRadarError:       return "sensor_error";
    case GateVerdict::RefusedOffCodeNotReal:   return "off_code_not_real";
  }
  return kReasonInvalid;
}

uint32_t retryAfterSeconds(const GateDecision &decision) {
  if (decision.verdict != GateVerdict::RefusedCompressorRest &&
      decision.verdict != GateVerdict::RefusedTooFast) {
    return 0;
  }
  // Rounded up, without the "+ 999" that would overflow near UINT32_MAX.
  return decision.waitMs / 1000 + (decision.waitMs % 1000 != 0 ? 1 : 0);
}

const char *schemaSource(AcSource source) {
  switch (source) {
    case AcSource::Button:     return "button";
    case AcSource::Serial:     return "local";
    case AcSource::Automation: return "automation";
    case AcSource::Network:    return "app";
  }
  return nullptr;
}
