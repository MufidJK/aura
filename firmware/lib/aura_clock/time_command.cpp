#include "time_command.h"

#include <stddef.h>

namespace {

constexpr uint32_t kSecondsPerDay = 86400;

// 'd' stands for one digit; every other character must be typed as shown.
constexpr char kTimeCommandPattern[] = "time dddd-dd-dd dd:dd:dd";
constexpr size_t kTimeCommandLength = sizeof(kTimeCommandPattern) - 1;

// Positions of the numbers in the pattern above.
constexpr size_t kYearAt = 5;
constexpr size_t kMonthAt = 10;
constexpr size_t kDayAt = 13;
constexpr size_t kHourAt = 16;
constexpr size_t kMinuteAt = 19;
constexpr size_t kSecondAt = 22;

bool isDigit(char c) { return c >= '0' && c <= '9'; }

// The line is known to hold only digits at these positions.
int32_t readNumber(const char *text, size_t digits) {
  int32_t value = 0;
  for (size_t i = 0; i < digits; i++) {
    value = value * 10 + (text[i] - '0');
  }
  return value;
}

// Days from 1970-01-01 to this date of the proleptic Gregorian calendar
// (Howard Hinnant's days_from_civil). The year is at least 1970 here.
int32_t daysFromCivil(int32_t year, int32_t month, int32_t day) {
  year -= month <= 2 ? 1 : 0;
  const int32_t era = year / 400;
  const int32_t yearOfEra = year - era * 400;                       // 0 to 399
  const int32_t monthIndex = month > 2 ? month - 3 : month + 9;     // March = 0
  const int32_t dayOfYear = (153 * monthIndex + 2) / 5 + day - 1;   // 0 to 365
  const int32_t dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;
  return era * 146097 + dayOfEra - 719468;
}

}  // namespace

bool isLeapYear(uint16_t year) {
  return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

uint8_t daysInMonth(uint16_t year, uint8_t month) {
  static constexpr uint8_t kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (month < 1 || month > 12) return 0;
  if (month == 2 && isLeapYear(year)) return 29;
  return kDays[month - 1];
}

bool parseTimeCommand(const char *line, uint32_t &utcSeconds) {
  if (line == nullptr) return false;

  // Checks the length and every character before any number is read.
  for (size_t i = 0; i < kTimeCommandLength; i++) {
    if (line[i] == '\0') return false;  // too short
    const bool matches = kTimeCommandPattern[i] == 'd' ? isDigit(line[i])
                                                       : line[i] == kTimeCommandPattern[i];
    if (!matches) return false;
  }
  if (line[kTimeCommandLength] != '\0') return false;  // too long

  const int32_t year = readNumber(line + kYearAt, 4);
  const int32_t month = readNumber(line + kMonthAt, 2);
  const int32_t day = readNumber(line + kDayAt, 2);
  const int32_t hour = readNumber(line + kHourAt, 2);
  const int32_t minute = readNumber(line + kMinuteAt, 2);
  const int32_t second = readNumber(line + kSecondAt, 2);

  if (year < kMinClockYear || year > kMaxClockYear) return false;
  if (month < 1 || month > 12) return false;
  if (day < 1 || day > daysInMonth(static_cast<uint16_t>(year), static_cast<uint8_t>(month))) {
    return false;
  }
  if (hour > 23 || minute > 59 || second > 59) return false;

  // Years 2024 to 2099 are all after 1970, so the days and the result are
  // positive, and 2099 still fits in 32 bits.
  const int32_t days = daysFromCivil(year, month, day);
  const int64_t wibSeconds =
      static_cast<int64_t>(days) * kSecondsPerDay + hour * 3600 + minute * 60 + second;
  utcSeconds = static_cast<uint32_t>(wibSeconds - kWibOffsetSeconds);
  return true;
}

CivilTime civilFromUnix(uint32_t unixSeconds) {
  const int32_t days = static_cast<int32_t>(unixSeconds / kSecondsPerDay);
  const uint32_t secondOfDay = unixSeconds % kSecondsPerDay;

  // Howard Hinnant's civil_from_days.
  const int32_t shifted = days + 719468;
  const int32_t era = shifted / 146097;
  const int32_t dayOfEra = shifted - era * 146097;  // 0 to 146096
  const int32_t yearOfEra =
      (dayOfEra - dayOfEra / 1460 + dayOfEra / 36524 - dayOfEra / 146096) / 365;
  const int32_t dayOfYear = dayOfEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100);
  const int32_t monthIndex = (5 * dayOfYear + 2) / 153;  // March = 0
  const int32_t day = dayOfYear - (153 * monthIndex + 2) / 5 + 1;
  const int32_t month = monthIndex < 10 ? monthIndex + 3 : monthIndex - 9;
  const int32_t year = yearOfEra + era * 400 + (month <= 2 ? 1 : 0);

  CivilTime time = {};
  time.year = static_cast<uint16_t>(year);
  time.month = static_cast<uint8_t>(month);
  time.day = static_cast<uint8_t>(day);
  time.hour = static_cast<uint8_t>(secondOfDay / 3600);
  time.minute = static_cast<uint8_t>(secondOfDay % 3600 / 60);
  time.second = static_cast<uint8_t>(secondOfDay % 60);
  return time;
}
