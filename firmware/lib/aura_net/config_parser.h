// Parser of the `config` message (SCHEMA.md v0.2 section 4.3). Plain C++ with no Arduino
// headers (it uses ArduinoJson, which is header-only), so it can be unit-tested on a
// computer.
//
// This firmware applies three settings, in RAM only (the broker keeps `config`
// retained, so it comes back at every connect):
//   empty_off         bool           the empty-room auto-off is enabled
//   empty_timeout_s   whole number   300 to 7200 seconds, the empty-room timeout
//   quiet_mode        bool           the buzzer is quiet
// screen_off_when_dark and schedules are in the schema but not in this version: they
// are ignored, and the parser says they were present (ignoredScreenOffWhenDark,
// ignoredSchedules) so that config/current can report them as ignored. Their type is
// not checked. Any other field is ignored without a report.
//
// All or nothing: a wrong type or an out-of-range value in ANY of the three settings,
// or a `v` that is not the number 1, rejects the whole message and no hasXxx flag is
// set, so nothing is half applied. `badField` names the field (nullptr when the
// message as a whole is the problem: too long, not JSON, not an object).

#pragma once

#include <stddef.h>
#include <stdint.h>

// SCHEMA.md v0.2 section 4.3 (Proposed limits).
constexpr uint32_t kConfigEmptyTimeoutMinS = 300;
constexpr uint32_t kConfigEmptyTimeoutMaxS = 7200;
// The same size as a command: the MQTT task copies at most this much of a message.
constexpr size_t kMaxConfigPayloadBytes = 512;

struct ParsedConfig {
  bool ok = false;
  const char *reason = nullptr;    // "invalid" when !ok (reason.h); static text
  const char *badField = nullptr;  // static text, or nullptr

  bool hasEmptyOff = false;
  bool emptyOff = false;
  bool hasEmptyTimeout = false;
  uint32_t emptyTimeoutS = 0;
  bool hasQuietMode = false;
  bool quietMode = false;

  bool ignoredScreenOffWhenDark = false;
  bool ignoredSchedules = false;
};

// payload does not need a terminating zero.
ParsedConfig parseConfig(const char *payload, size_t length);
