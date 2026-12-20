#include "rtc_clock.h"

#include <Arduino.h>
#include <Wire.h>

#include "bus_scan.h"

namespace {

// Indonesia has no daylight saving time, so the offset never changes.
constexpr int32_t kWibOffsetSeconds = 7 * 3600;
constexpr uint16_t kMinValidYear = 2026;
constexpr uint16_t kMaxValidYear = 2099;  // the last year RTClib handles

// 'd' stands for one digit; every other character must be typed as shown.
constexpr char kTimeCommandPattern[] = "time dddd-dd-dd dd:dd:dd";
constexpr size_t kTimeCommandLength = sizeof(kTimeCommandPattern) - 1;
// "YYYY-MM-DD HH:MM:SS", with room for any field values the compiler allows for.
constexpr size_t kDateTimeTextSize = 32;
constexpr size_t kCommandBufferSize = 40;

RTC_DS3231 rtc;
uint8_t rtcAddress = 0;  // 0 until the clock has been started

// RTClib does not report I2C errors, so check that the chip answers first.
bool clockAnswers() {
  return rtcAddress != 0 && deviceAnswers(rtcAddress);
}

// Used only if the RTC lost power, so the clock is roughly right until someone
// sets it. __DATE__ and __TIME__ are the laptop's local time (WIB).
void setClockFromBuildTime() {
  rtc.adjust(DateTime(__DATE__, __TIME__) - TimeSpan(kWibOffsetSeconds));
  Serial.println();
  Serial.println("WARNING: the RTC lost power. Its time was set from the build time,");
  Serial.println("so it may be a few minutes off (more if the build is old).");
  Serial.println("If this appears after a normal unplug, the CR2032 is flat or missing.");
}

void formatDateTime(char (&text)[kDateTimeTextSize], const DateTime &time) {
  snprintf(text, sizeof(text), "%04u-%02u-%02u %02u:%02u:%02u", time.year(),
           time.month(), time.day(), time.hour(), time.minute(), time.second());
}

void printWibAndUtc(const DateTime &utc) {
  char wibText[kDateTimeTextSize];
  char utcText[kDateTimeTextSize];
  formatDateTime(wibText, toWib(utc));
  formatDateTime(utcText, utc);
  Serial.printf("%s WIB | %s UTC", wibText, utcText);
}

int parseNumber(const char *text, int digits) {
  int value = 0;
  for (int i = 0; i < digits; i++) {
    value = value * 10 + (text[i] - '0');
  }
  return value;
}

// Reads "time YYYY-MM-DD HH:MM:SS" (WIB) and gives the same moment as UTC Unix
// time. Returns false if the format or any value is wrong.
bool parseTimeCommand(const char *line, uint32_t &utcSeconds) {
  if (strlen(line) != kTimeCommandLength) return false;
  for (size_t i = 0; i < kTimeCommandLength; i++) {
    const bool matches = kTimeCommandPattern[i] == 'd'
                             ? isdigit(static_cast<unsigned char>(line[i])) != 0
                             : line[i] == kTimeCommandPattern[i];
    if (!matches) return false;
  }

  // Positions of the numbers in the pattern above.
  const int year = parseNumber(line + 5, 4);
  const int month = parseNumber(line + 10, 2);
  const int day = parseNumber(line + 13, 2);
  const int hour = parseNumber(line + 16, 2);
  const int minute = parseNumber(line + 19, 2);
  const int second = parseNumber(line + 22, 2);

  // RTClib's isValid() must not see a month above 12: it would read past its
  // table of month lengths.
  if (year < kMinValidYear || year > kMaxValidYear || month < 1 || month > 12 ||
      day < 1 || day > 31 || hour > 23 || minute > 59 || second > 59) {
    return false;
  }
  const DateTime wib(year, month, day, hour, minute, second);
  if (!wib.isValid()) return false;  // dates such as 30 February
  utcSeconds = wib.unixtime() - kWibOffsetSeconds;
  return true;
}

void handleCommand(const char *line) {
  uint32_t utcSeconds = 0;
  if (!parseTimeCommand(line, utcSeconds)) {
    Serial.printf("Not understood. Expected: time YYYY-MM-DD HH:MM:SS in WIB, year %u to %u,\n",
                  kMinValidYear, kMaxValidYear);
    Serial.println("for example: time 2026-12-22 14:30:00");
    return;
  }
  if (!clockAnswers()) {
    Serial.println("ERROR: RTC not found, time not set");
    return;
  }

  const DateTime utc(utcSeconds);
  rtc.adjust(utc);

  // RTClib does not report write errors either, so read the time back.
  const ClockReading reading = readClock();
  const int32_t difference = static_cast<int32_t>(reading.utc.unixtime() - utc.unixtime());
  if (!reading.valid || difference < 0 || difference > 1) {
    Serial.println("ERROR: the RTC did not take the new time, try again");
    return;
  }
  Serial.print("Time set: ");
  printWibAndUtc(reading.utc);
  Serial.println();
}

}  // namespace

void startClock(uint8_t address) {
  // Once per boot, so the time is never overwritten while the program runs.
  if (rtcAddress != 0) return;
  if (!rtc.begin(&Wire)) {
    Serial.println("ERROR: DS3231 could not be started");
    return;
  }
  rtcAddress = address;
  if (clockAnswers() && rtc.lostPower()) {
    setClockFromBuildTime();
  }
}

ClockReading readClock() {
  if (!clockAnswers()) return {false, DateTime()};

  const DateTime utc = rtc.now();
  const bool valid = utc.isValid() &&
                     utc.unixtime() >= DateTime(kMinValidYear, 1, 1).unixtime();
  return {valid, utc};
}

DateTime toWib(const DateTime &utc) {
  return utc + TimeSpan(kWibOffsetSeconds);
}

void printClock() {
  if (rtcAddress == 0) return;
  const ClockReading reading = readClock();
  if (!reading.valid) {
    Serial.println("ERROR: RTC time is not valid. Set it: time YYYY-MM-DD HH:MM:SS");
    return;
  }
  Serial.print("RTC: ");
  printWibAndUtc(reading.utc);
  Serial.printf(" | chip %.2f C (not the room temperature)\n", rtc.getTemperature());
}

// Collects typed characters into a line. CR, LF, or both end it.
void readSerialCommands() {
  static char line[kCommandBufferSize];
  static size_t length = 0;
  static bool tooLong = false;

  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    // The monitor sends keys as they are typed, so typos arrive with their
    // corrections (Backspace or Delete).
    if (c == '\b' || c == 0x7F) {
      if (length > 0) length--;
      continue;
    }
    if (c != '\r' && c != '\n') {
      if (length < sizeof(line) - 1) {
        line[length++] = c;
      } else {
        tooLong = true;
      }
      continue;
    }
    if (length == 0) continue;  // the second half of CR+LF, or an empty line

    line[length] = '\0';
    // A cut-off line must not be accepted as a command.
    handleCommand(tooLong ? "" : line);
    length = 0;
    tooLong = false;
  }
}
