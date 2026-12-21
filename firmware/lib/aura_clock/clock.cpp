// Device-only file: skipped by the native unit-test build (pio test -e native).
#ifdef ARDUINO

#include "clock.h"

#include <RTClib.h>

#include "time_command.h"

namespace {

// The first second of kMinClockYear, UTC. A reading before it means the chip was
// reset (the DS3231 starts at the year 2000).
constexpr uint32_t kMinValidUnix = 1704067200;  // 2024-01-01 00:00:00 UTC
static_assert(kMinClockYear == 2024, "kMinValidUnix is the start of kMinClockYear");

}  // namespace

bool Clock::answers() const {
  if (wire_ == nullptr) return false;
  wire_->beginTransmission(address_);
  return wire_->endTransmission() == 0;
}

bool Clock::begin(TwoWire &wire, uint8_t address) {
  wire_ = &wire;
  address_ = address;
  present_ = false;
  timeSet_ = false;
  if (!answers()) return false;

  // Built here, not as a global, and only once.
  static RTC_DS3231 chip;
  chip_ = &chip;
  if (!chip_->begin(&wire)) return false;
  present_ = true;

  // The oscillator-stop flag is set when the chip lost power, and cleared only
  // by writing the time. Nothing is written here.
  timeSet_ = !chip_->lostPower();
  return true;
}

ClockReading Clock::read() {
  if (!present_) return {false, 0};
  if (!answers()) {
    failedReads_++;
    if (consecutiveFailures_ < UINT32_MAX) consecutiveFailures_++;
    return {false, 0};
  }
  consecutiveFailures_ = 0;

  // The flag can be set while running too, if the supply and the battery both fail.
  if (chip_->lostPower()) timeSet_ = false;
  if (!timeSet_) return {false, 0};

  const uint32_t utcSeconds = chip_->now().unixtime();
  if (utcSeconds < kMinValidUnix) {
    timeSet_ = false;
    return {false, 0};
  }
  return {true, utcSeconds};
}

SetClockResult Clock::setUtc(uint32_t utcSeconds) {
  if (!present_ || !answers()) return SetClockResult::NoClock;

  chip_->adjust(DateTime(utcSeconds));  // also clears the oscillator-stop flag

  // RTClib does not report write errors, so read the time back. A second may
  // have passed in between.
  const uint32_t readBack = chip_->now().unixtime();
  const uint32_t difference = readBack - utcSeconds;
  if (difference > 1) return SetClockResult::NotTaken;

  timeSet_ = true;
  return SetClockResult::Ok;
}

ClockStatus Clock::status() const {
  if (!present_) return ClockStatus::NotStarted;
  if (consecutiveFailures_ >= kClockErrorFailureCount) return ClockStatus::Error;
  return timeSet_ ? ClockStatus::Ok : ClockStatus::NotSet;
}

#endif  // ARDUINO
