// The room temperatures of the last 3 AC sessions, for the cooling forecast (PRD FR-21), and
// their stored form as bytes. Plain C++ with no Arduino headers, so it can be unit-tested on
// a computer. cooling_recorder.* makes the sessions, cooling_store.* keeps the bytes in flash.
//
// The device only remembers and sends these numbers: the dashboard calculates the forecast.
//
// The bytes (format version 1), little endian:
//
//   offset  size  field
//        0     1  format version (1)
//        1     1  N, the number of sessions (0 to 3)
//        2   38N  the sessions, oldest first: 19 temperatures in tenths of a degree, signed,
//                 kNoTemperature for a missing one
//
// There is no checksum here: NVS checks its own. If the format changes, raise
// kCoolingFormatVersion: old bytes are then refused, not misread.

#pragma once

#include <stddef.h>
#include <stdint.h>

// One temperature every 5 minutes, from the moment the AC turned on to 90 minutes later. The
// dashboard looks 30 minutes ahead during the first 60 minutes, so it needs no more.
constexpr uint32_t kCoolingStepMinutes = 5;
constexpr size_t kCoolingPoints = 19;
constexpr size_t kCoolingSessionsKept = 3;
constexpr int16_t kNoTemperature = INT16_MIN;

struct CoolingSession {
  int16_t tenthsC[kCoolingPoints];
};

struct CoolingHistory {
  uint8_t count = 0;
  CoolingSession sessions[kCoolingSessionsKept] = {};  // oldest first
};

// Adds the newest session. With 3 sessions already there, the oldest one goes.
void addCoolingSession(CoolingHistory &history, const CoolingSession &session);

constexpr uint8_t kCoolingFormatVersion = 1;
constexpr size_t kCoolingBytesMax = 2 + kCoolingSessionsKept * kCoolingPoints * 2;  // 116

// Writes the bytes and returns their number.
size_t encodeCoolingHistory(const CoolingHistory &history, uint8_t (&bytes)[kCoolingBytesMax]);

// False, with an empty history, for bytes that encodeCoolingHistory() did not make.
bool decodeCoolingHistory(const uint8_t *bytes, size_t length, CoolingHistory &history);
