// The words of SCHEMA.md v0.2 for a refused command: the `reason` of the cmd/result
// message and of the cmd_refused event, and the `ac.source` values. Plain C++ with no
// Arduino or library headers, so it can be unit-tested on a computer.

#pragma once

#include <stdint.h>

#include "ac_types.h"
#include "safety_gate.h"

// Reasons for a message that never reached the safety gate.
constexpr char kReasonInvalid[] = "invalid";          // not valid JSON, wrong field, bad value
constexpr char kReasonUnsupported[] = "unsupported";  // valid, but this version does not do it

// The SCHEMA reason of a gate verdict:
//   RefusedNoCode            no_code
//   RefusedTooFast           too_fast
//   RefusedCompressorRest    compressor_wait
//   RefusedAutomationOn      automation_on
//   RefusedBootGrace         boot_grace
//   RefusedPresenceUnknown   presence_unknown
//   RefusedPresenceDegraded  presence_degraded
//   RefusedRadarError        sensor_error
//   RefusedOffCodeNotReal    off_code_not_real
// nullptr for GateVerdict::Send (it is not a refusal); "invalid" for a value outside
// the list. The strings are static.
const char *schemaReason(GateVerdict verdict);

// `retry_after_s` of a refusal: the wait of the decision rounded UP to whole seconds
// (a wait is never reported shorter than it is). Only the two verdicts that carry a
// wait (compressor rest, too fast) give a number; 0 for every other decision.
uint32_t retryAfterSeconds(const GateDecision &decision);

// The `ac.source` value of SCHEMA.md for a source: "button", "local" (the serial
// commands are the local interface), "automation", "app" (a command over MQTT).
// nullptr for a value outside the list. The strings are static.
const char *schemaSource(AcSource source);
