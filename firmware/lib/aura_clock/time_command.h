// The "time YYYY-MM-DD HH:MM:SS" serial command and the time arithmetic behind
// it. Plain C++ with no Arduino or library headers, so it can be unit-tested on
// a computer.
//
// The clock keeps UTC. The command is typed in WIB (UTC+7, no daylight saving
// time) and the screen shows WIB. All times here are Unix time in seconds (UTC)
// unless the name says WIB.

#pragma once

#include <stdint.h>

// Indonesia has no daylight saving time, so the offset never changes.
constexpr int32_t kWibOffsetSeconds = 7 * 3600;

// Years accepted by the command. The first is the year of the project; the last
// is the last year RTClib handles (the DS3231 itself counts years 2000 to 2099).
constexpr uint16_t kMinClockYear = 2024;
constexpr uint16_t kMaxClockYear = 2099;

// Date and time of day, as people write them.
struct CivilTime {
  uint16_t year;
  uint8_t month;   // 1 to 12
  uint8_t day;     // 1 to 31
  uint8_t hour;    // 0 to 23
  uint8_t minute;  // 0 to 59
  uint8_t second;  // 0 to 59
};

bool isLeapYear(uint16_t year);

// Days in this month (1 to 12) of this year; 0 for a month outside 1 to 12.
uint8_t daysInMonth(uint16_t year, uint8_t month);

// Reads a whole command line, "time YYYY-MM-DD HH:MM:SS", with the time in WIB,
// and gives the same moment as UTC Unix time. The format is exactly this one,
// with single spaces and every number with all its digits (the same as the
// block 3 test). Returns false, and leaves utcSeconds untouched, if the format is
// wrong, a value is out of range, the day does not exist in that month (30
// February, 29 February of a year that is not a leap year), or the year is
// outside kMinClockYear to kMaxClockYear.
bool parseTimeCommand(const char *line, uint32_t &utcSeconds);

// The calendar date and time of day of a Unix time.
CivilTime civilFromUnix(uint32_t unixSeconds);

// The Unix time shifted so that civilFromUnix() gives the WIB wall clock.
inline uint32_t wibFromUtc(uint32_t utcSeconds) {
  return utcSeconds + static_cast<uint32_t>(kWibOffsetSeconds);
}
