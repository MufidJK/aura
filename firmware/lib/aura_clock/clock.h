// The DS3231 real-time clock. It keeps UTC; the screen shows WIB (see
// time_command.h).
//
// Proposed rule (principle 5, fail safe): unlike the block 3 test, this clock is
// NEVER set from the build time. If the RTC lost power, the time is "not set"
// until someone types the time command. A wrong time that looks right is worse
// than no time.

#pragma once

#include <Wire.h>
#include <stdint.h>

class RTC_DS3231;

constexpr uint8_t kRtcAddress = 0x68;  // ARCHITECTURE.md, section 4

// Failed reads in a row before the status is Error, the same count as for the
// other sensors (kSensorErrorFailureCount in lib/aura_temperature/).
constexpr uint32_t kClockErrorFailureCount = 3;

enum class ClockStatus : uint8_t {
  NotStarted,  // no RTC answered at boot
  NotSet,      // the RTC lost power: the time is not known until it is set
  Ok,
  Error,       // the RTC stopped answering
};

// utcSeconds is only meaningful when valid is true.
struct ClockReading {
  bool valid;
  uint32_t utcSeconds;
};

enum class SetClockResult : uint8_t {
  Ok,
  NoClock,    // no RTC at boot or it does not answer
  NotTaken,   // written, but the read-back did not match
};

class Clock {
 public:
  // Starts the DS3231 at this address on a bus that is already started. False if
  // it does not answer or cannot be started: the clock then stays NotStarted.
  // Never changes the time of the chip.
  bool begin(TwoWire &wire, uint8_t address);

  // Reads the chip now: two short I2C transfers, about 1 ms at 100 kHz. Call it
  // about once per second. Not valid unless status() is Ok.
  ClockReading read();

  // Sets the chip to this UTC time and reads it back. This is the only place
  // where the time of the chip is written.
  SetClockResult setUtc(uint32_t utcSeconds);

  ClockStatus status() const;

  uint32_t failedReads() const { return failedReads_; }
  uint32_t consecutiveFailures() const { return consecutiveFailures_; }

 private:
  // RTClib does not report I2C errors, so ask the chip first.
  bool answers() const;

  TwoWire *wire_ = nullptr;
  RTC_DS3231 *chip_ = nullptr;
  uint8_t address_ = 0;
  bool present_ = false;
  bool timeSet_ = false;
  uint32_t failedReads_ = 0;
  uint32_t consecutiveFailures_ = 0;
};
