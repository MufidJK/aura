// BH1750 light sensor (PRD FR-03). It decides nothing: aura_ui/screen_power uses
// the value to switch the screen. A missing or failed BH1750 is not fatal for
// the rest of the device.
//
// update() never waits (PRD NFR-03): it reads at most once per second, and a
// read is one short I2C transfer (about 0.5 ms at 100 kHz).

#pragma once

#include <Wire.h>
#include <stdint.h>

class BH1750;

constexpr uint8_t kBh1750Address = 0x23;  // ARCHITECTURE.md, section 4

// Proposed (to be confirmed by the team). Continuous high-resolution mode
// measures in at most 180 ms, so a read once per second always finds a new value.
constexpr uint32_t kLightReadIntervalMs = 1000;
// Failed reads in a row before the status is Error, the same count as for the
// other sensors (kSensorErrorFailureCount in lib/aura_temperature/).
constexpr uint32_t kLightErrorFailureCount = 3;
// Proposed: in the Error state the sensor is configured again this often, in case
// it lost its power and went to sleep. The attempt blocks for about 20 ms (the
// BH1750 library waits 10 ms twice).
constexpr uint32_t kLightRetryIntervalMs = 10000;

enum class LightStatus : uint8_t {
  NotStarted,  // no BH1750 answered at boot
  Waiting,     // started, no value yet
  Ok,
  Error,
};

class LightSensor {
 public:
  // Starts the sensor at this address on a bus that is already started. False if
  // it does not answer: the status stays NotStarted. Blocks for about 20 ms, at
  // boot only.
  bool begin(TwoWire &wire, uint8_t address);

  // Call on every loop. Reads when kLightReadIntervalMs has passed.
  void update(uint32_t nowMs);

  LightStatus status() const;
  // The last good value, in lux, and its age. Meaningful when status() is Ok.
  float lux() const { return lux_; }
  uint32_t ageMs(uint32_t nowMs) const { return nowMs - lastGoodMs_; }

  uint32_t goodReads() const { return goodReads_; }
  uint32_t failedReads() const { return failedReads_; }
  uint32_t consecutiveFailures() const { return consecutiveFailures_; }

 private:
  BH1750 *meter_ = nullptr;
  uint8_t address_ = 0;
  bool started_ = false;
  bool hasValue_ = false;
  bool reconfigured_ = false;  // in Error: configured again, waiting for a read
  float lux_ = 0;
  uint32_t lastGoodMs_ = 0;
  uint32_t lastReadMs_ = 0;
  uint32_t lastRetryMs_ = 0;
  uint32_t goodReads_ = 0;
  uint32_t failedReads_ = 0;
  uint32_t consecutiveFailures_ = 0;
};
