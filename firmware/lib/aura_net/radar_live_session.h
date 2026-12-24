// The live radar session of the `radar_live` command (SCHEMA.md v0.3 section 4.1):
// how long the device sends `radar/live`, and when each message is due. Plain C++ with
// no Arduino headers, so it can be unit-tested on a computer.
//
// The rules (decided 24 Dec 2026):
//   - a request starts a session of kRadarLiveSessionMs, or renews it: the time then
//     counts from the renewal
//   - there is no stop: without a renewal the session ends by itself
//   - a message is due at the start and then every kRadarLiveIntervalMs, on a fixed grid
//     from the start. A late pass of loop() does not move the grid, a gap of several
//     intervals gives one message and not a burst, and a renewal changes nothing here
//
// Every function takes the time (millis()). It is safe when millis() goes back to 0, but
// a call must never get an EARLIER time than the last request(): it would look like a
// time long after the end. Use one time value for a whole pass of loop().

#pragma once

#include <stdint.h>

class RadarLiveSession {
 public:
  // Starts or renews the session. True if it STARTED (it was not running).
  bool request(uint32_t nowMs);

  // Call it in every pass of loop(). True once, when the session has just ended. It also
  // makes the end final: without it the session would look alive again when millis()
  // comes round after 49.7 days.
  bool update(uint32_t nowMs);

  bool running(uint32_t nowMs) const;

  // True when a message must be sent now, and marks it as sent: a message that could not
  // be sent is not repeated.
  bool takeMessageDue(uint32_t nowMs);

  // Rounded up; 0 when not running.
  uint32_t secondsLeft(uint32_t nowMs) const;

 private:
  bool active_ = false;         // started, and update() has not seen the end yet
  uint32_t requestedMs_ = 0;    // the last request: the session ends 60 s after it
  bool firstMessageDue_ = false;
  uint32_t gridMs_ = 0;         // the last point of the message grid that was used
};
